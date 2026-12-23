/* Loads the built bundle, opens its editor in an off-screen window and drives it
 * with real AppKit events. usage: gui_test "build/Mono Extra.clap" [snapshot-dir or "-" [part]]
 * Its parts run side by side, each in a process of its own, and on a clock of their own: nothing sleeps.
 *  - trigs: a click toggles; a long press does not; right-click and ctrl-click
 *    latch a hold; a drag on a knob then writes a lock, not the kit value
 *  - a held step's locked knob has a faint dot at the stored value, which follows the host's changes
 *  - clicking a knob while holding locks / unlocks it; CLR LOCKS clears the step
 *  - VEL and KEY SETUP open KIT ASSIGN's rows in windows that take the mouse while open
 *  - KEYBOARD CAPTURE is on in a new editor, or as DEFAULT kept it, and survives a hide: 12345678qwertyui hold
 *    trigs, by physical key; other keys stay the host's; off, the keyboard is ignored
 *  - holds end when the window hides, closes, or (for keys) loses focus
 *  - a drag is one gesture; a drag cut short by closing still ends its gesture
 *  - a modulated knob keeps its needle at the base; turning a stepped knob shows no modulation
 *  - a MIDI note draws a line under its step, which fades
 *  - a scroll up turns clockwise and raises, natural scrolling or not, by a wheel, by fingers and as they glide
 *  - a scroll or drag belongs to the trigs held when it began: momentum after a key
 *    is released moves neither the kit value nor the lock
 *  - CPY and PST under a selected trig copy its trig and all its locks
 *  - a press on an LFO tab slides across the tabs; turning PAGE redraws DEST's name
 *  - each LFO tab graphs its LFO: a moving dot redraws it, a still or very fast LFO does not,
 *    a moving dot trails a blue plume, and a very fast LFO's whole wave fades to pink
 *  - INTL replaces the dot with a moving gated wave, including held voices and dense pulses
 *  - in ordinary HOLD the dot stays where the LFO trig sampled it while the LFO runs on; POLY draws one
 *    for each voice holding a key
 *  - SCALE: the speed cycles; a page button shows its page on the pads, and one past the
 *    end extends the pattern, filling each empty page it reaches as the unit does; LEN
 *    drags, and a shorter pattern sends the pads back to page 1; switching pages lets go
 *    of held trigs; the playing page's button shows the playhead
 *  - a right-click or ctrl-click on a page selects it: CPY copies its trigs and all its locks, PST
 *    replaces another page with them, PST LOCKS its locks only, each paste one undo step
 *  - a knob's or slider's value lights up under the mouse; a double-click on it types a
 *    new one in any of its forms (numbers, names, ratios, Hz), Enter or a click elsewhere
 *    takes it, Esc drops it, text that reads as no value beeps; while a step is held it
 *    types the lock; a double-click elsewhere on the knob still resets it
 *  - DTIM has the echo's distance on a second line, which follows the tempo, the bar, a held lock, a sounding
 *    one and modulation; a length typed there picks the nearest DTIM, or locks it
 *  - an FX machine's editor (PHASER): its unused knob takes no typing, its INP
 *    reads 0.0 at 64 and takes a typed -6
 *  - every FX machine's knobs have what they do in real units on a second line, which fits; DEP's follows DEL, a held lock of
 *    it, a sounding one and its modulation; a text with a unit typed picks the nearest value, or locks it; AMP's and FILT's
 *    likewise, WDTH's following BASE and the key tracking's switch, and TRK LV's dB beside its number; EFX's and the synth
 *    machines' too, DWID's following DBAS; DPTH's and ADD's only on PTCH, following DEST, also in the SETUP windows
 *  - Hide Precise Values: every editor and every host's texts at once, but the unit's own; kept in the settings file beside
 *    what else is there; a change of the file from elsewhere is followed; what cannot be saved changes nothing
 *  - the size: saved in the state but not in a preset, not moved by a load once the editor was
 *    opened, marked dirty once when a resize has paused and never by opening; the default size
 *    is what new instances and old states open at, and a bad settings file is the design size
 *  - the size sign: faint until the pointer is on it; a press, left, right or ctrl, opens its menu, with a tick at the
 *    present size and those that do not fit the screen gray; a size asks the host for it, and the window is moved onto its
 *    screen; a refusal beeps; the last line makes the present size the default; the keys held are let go, and
 *    closing or destroying the editor closes the menu
 *  - the window dragged by each edge and corner, as Bitwig does it: the edge or the corner stays by the pointer and what is not
 *    dragged stays where it was, past the limits too; out and back is as before; with Option the centre stays, with Shift what
 *    is not dragged does, pressed and let go in the middle too; in a host that keeps another corner and outside a drag the window is not moved
 *  - an LFO's pin, dragged from its tab: the knob under it is the LFO's PAGE and DEST at once, the
 *    host hearing of it only at the drop, as one undo step; dropped on nothing, or with Esc, or when
 *    the editor closes, it is as before; while a step is held it writes that step's locks; the
 *    pointer is a closed hand meanwhile; a right-click or ctrl-click takes it with no button held, until a
 *    press on a knob, another right-click or Esc; what only hovers is not saved, and a state loaded under it stays
 *  - a right-click anywhere in the editor selects its window, and makes the app active where it is not
 *  - every machine's title: its own icon, plain until a held step locks one of its knobs, then
 *    amber with the count after the name
 *  - A, S and D are REC, ERASE while held and CLR LOCKS, by the keys' place, with KEYBOARD CAPTURE: what the buttons do, through
 *    the window's event path; REC, key or button, held longer than a tap is on until it is let go; ERASE ends when its key and the mouse are both up, and whatever keeps the key's release
 *    from coming (Cmd, the focus, capture, the menu, hiding) ends it; nothing to clear is no undo step; a pin on its way or a typed
 *    value keeps them out
 *  - while its window has the keys the editor has a frame; the letters and KEYBOARD CAPTURE's ON are bright while a key would reach it
 *  - REC: while the host plays, a knob turned, scrolled, typed into or reset locks the nearest step and not the
 *    parameter, one held down, or being scrolled, locks every step that comes; a trackpad's scroll and a wheel's do and
 *    look as a drag does, clock by clock; ERASE takes trigs and locks away; a pass is one undo
 *    step; the host's stop, closing and a loaded state end it; with a step held knobs lock that step as ever
 *  - Esc drops a value being typed, else closes a setup window, else lets go of every latched
 *    trig, else asks the host to close the editor, with KEYBOARD CAPTURE on or off; not a repeat, not with a modifier, not another
 *    window's, not while hidden; the host may hide or destroy the editor inside its answer; in
 *    Bitwig it presses the window's close button instead, where the window has one
 *  - with no font, or an exception while drawing, the editor draws on and logs it; a text left out is
 *    drawn again soon after, and a font once had is never asked for again
 *  - a trig is one named step in the host's undo, a lock drag one step, and no change stays open
 *  - patterns: the editor shows and edits the one playing, and the next at the end; PATTERN's button reads a waiting change and
 *    opens the grid on the one playing, which marks those with something; a click picks, a right-click, a ctrl-click and the
 *    arrows move the frame CPY and PST act on, Return picks it; an empty pattern is not copied; a paste is one undo step */
#import <Cocoa/Cocoa.h>
#include <signal.h>
#include <sys/wait.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
#include <mach/mach.h>
#include <spawn.h>
#include <sys/stat.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include "../source/mono_six_sysex.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <clap/ext/draft/undo.h>
#include <clap/ext/state-context.h>
#include "../source/mono_track_ui.h"

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); exit(1); } } while (0)
enum { PAT = 8 + 8 * P_BANK, LOCKS = PAT + 10, WIDTH = LOCKS + UI_STEPS * UI_LOCKS, STATE = WIDTH + 2 };

static int flushes, begins, ends, values;
static void host_flush(const clap_host_params_t *x);
static int rescans, textRescans;   /* of the values; of the texts */
static void h_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; rescans += (f & CLAP_PARAM_RESCAN_VALUES) != 0; textRescans += (f & CLAP_PARAM_RESCAN_TEXT) != 0; }
static void h_clear(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static void h_flush(const clap_host_t *h) { (void)h; ++flushes; }
static const clap_host_params_t host_params = {h_rescan, h_clear, h_flush};
/* the host's undo: each pattern edit is a step, a drag one step; a change left open fails the test */
static int undoOpen, undoSteps, undoCancels;
static void saveMade(void);   /* the state as the host finds it in an undo step */
static bool superState;   /* SUPER is under test: its state is six tracks' and more, which super_test saves and loads */
static char undoName[64];
static void u_begin(const clap_host_t *h) { (void)h; CHECK(!undoOpen, "begin_change twice"); undoOpen = 1; }
static void u_cancel(const clap_host_t *h) { (void)h; CHECK(undoOpen, "cancel_change with none open"); undoOpen = 0; ++undoCancels; }
static void u_made(const clap_host_t *h, const char *name, const void *d, size_t n, bool can) {
   (void)h; (void)d; (void)n; (void)can;
   CHECK(name && *name, "change_made without a name");
   snprintf(undoName, sizeof undoName, "%s", name);
   if (!superState) saveMade();
   undoOpen = 0;
   ++undoSteps;
}
static void u_redo(const clap_host_t *h) { (void)h; }
static void u_sub(const clap_host_t *h, bool b) { (void)h; (void)b; }
static const clap_host_undo_t host_undo = {u_begin, u_cancel, u_made, u_redo, u_redo, u_sub};
static int dirties;
static void h_dirty(const clap_host_t *h) { (void)h; ++dirties; }
static const clap_host_state_t host_state = {h_dirty};
/* the host's request_hide: refuses, accepts, or hides or destroys the editor before it returns */
static const clap_plugin_t *P;
static int hides, hideMode;
static void h_hints(const clap_host_t *h) { (void)h; }
/* its request_resize: refuses, accepts and leaves the rest to the editor, or does as Bitwig: the window's top left corner stays */
static NSWindow *W;
static int resizes, resizeMode;
static uint32_t resizeW, resizeH;
static bool h_resize(const clap_host_t *h, uint32_t w, uint32_t k) {
   (void)h;
   ++resizes;
   resizeW = w;
   resizeH = k;
   if (resizeMode == 2) {
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      NSRect r = [W frameRectForContentRect:NSMakeRect(0, 0, w, k)];
      r.origin = NSMakePoint(NSMinX(W.frame), NSMaxY(W.frame) - r.size.height);
      [W setFrame:r display:NO];
      CHECK(g->set_size(P, w, k) && g->adjust_size(P, &w, &k) && w == resizeW && k == resizeH, "a size asked for is not kept: %ux%u", w, k);
   }
   return resizeMode != 0;
}
static bool h_show(const clap_host_t *h) { (void)h; return false; }
static bool h_hide(const clap_host_t *h) {
   (void)h;
   ++hides;
   const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
   if (hideMode == 2) g->hide(P);
   if (hideMode == 3) g->destroy(P);
   return hideMode != 0;
}
static void h_closed(const clap_host_t *h, bool d) { (void)h; (void)d; }
static const clap_host_gui_t host_gui = {h_hints, h_resize, h_show, h_hide, h_closed};
static const void *host_ext(const clap_host_t *h, const char *id) {
   (void)h;
   return !strcmp(id, CLAP_EXT_PARAMS) ? (const void *)&host_params : !strcmp(id, CLAP_EXT_UNDO) ? (const void *)&host_undo
        : !strcmp(id, CLAP_EXT_STATE) ? (const void *)&host_state : !strcmp(id, CLAP_EXT_GUI) ? (const void *)&host_gui : NULL;
}
static void host_cb(const clap_host_t *h) { (void)h; }
static int callbacks;   /* request_callback */
static void h_callback(const clap_host_t *h) { (void)h; ++callbacks; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "test", "", "", "1", host_ext, host_cb, host_cb, h_callback};

/* a host without undo */
static const void *plain_ext(const clap_host_t *h, const char *id) { return strcmp(id, CLAP_EXT_UNDO) ? host_ext(h, id) : NULL; }
static const clap_host_t plain = {CLAP_VERSION_INIT, NULL, "plain", "", "", "1", plain_ext, host_cb, host_cb, host_cb};

static const clap_host_t bitwig = {CLAP_VERSION_INIT, NULL, "Bitwig Studio", "", "", "6.1", host_ext, host_cb, host_cb, host_cb};
/* Bitwig's window closes later, as its delegate tells the rest of Bitwig */
/* a window that has the keys when told so, and counts what its editor passes on */
static BOOL keyed;
@interface KeyWin : NSWindow
@property int downs, ups, flags;
@end
@implementation KeyWin
- (BOOL)isKeyWindow { return keyed; }
- (void)keyDown:(NSEvent *)e { (void)e; ++_downs; }
- (void)keyUp:(NSEvent *)e { (void)e; ++_ups; }
- (void)flagsChanged:(NSEvent *)e { (void)e; ++_flags; }
@end
@interface CloseCounter : NSObject <NSWindowDelegate>
@property int asked;
@property BOOL destroy;
@end
@implementation CloseCounter
- (BOOL)windowShouldClose:(NSWindow *)w {
   (void)w;
   ++_asked;
   if (_destroy) ((const clap_plugin_gui_t *)P->get_extension(P, CLAP_EXT_GUI))->destroy(P);
   return NO;
}
@end

static bool out_push(const clap_output_events_t *o, const clap_event_header_t *e) {
   (void)o;
   begins += e->type == CLAP_EVENT_PARAM_GESTURE_BEGIN;
   ends += e->type == CLAP_EVENT_PARAM_GESTURE_END;
   values += e->type == CLAP_EVENT_PARAM_VALUE;
   return true;
}
static const clap_output_events_t out = {NULL, out_push};
static uint32_t no_size(const clap_input_events_t *e) { (void)e; return 0; }
static const clap_event_header_t *no_get(const clap_input_events_t *e, uint32_t i) { (void)e; (void)i; return NULL; }
static const clap_input_events_t none = {NULL, no_size, no_get};

typedef struct { uint8_t d[4 * STATE]; uint64_t n, pos; } Buf;   /* a version 10 state with up to four patterns */
static int64_t w(const clap_ostream_t *s, const void *p, uint64_t n) { Buf *b = s->ctx; if (n > sizeof b->d - b->n) return -1; memcpy(b->d + b->n, p, n); b->n += n; return (int64_t)n; }
static int64_t r(const clap_istream_t *s, void *p, uint64_t n) { Buf *b = s->ctx; if (n > b->n - b->pos) n = b->n - b->pos; memcpy(p, b->d + b->pos, n); b->pos += n; return (int64_t)n; }

static const clap_plugin_params_t *PA;
static NSWindow *W;
static NSView *V;

/* the editor's redraw requests, recorded */
static NSRect dirty[256];
static int ndirty;
static void (*invalidate)(id, SEL, NSRect);
/* What the checks look at they draw into a bitmap. Only two parts let macOS draw the window too, which nobody sees: it takes most of the time. */
static BOOL drawsLayer;
static void recordInvalidate(id self, SEL s, NSRect r) { if (ndirty < 256) dirty[ndirty++] = r; if (drawsLayer) invalidate(self, s, r); }
static BOOL redrawn(CGFloat x, CGFloat y) {
   for (int i = 0; i < ndirty; ++i)
      if (NSPointInRect(NSMakePoint(x, y), dirty[i])) return YES;
   return NO;
}
/* The editor's clock is the test's: it stands but for what the test lets pass, so nothing waits and no check depends on how busy
 * the machine is. It takes the place of CACurrentMediaTime in the bundle's import table. */
static double now_ = 1000;
static double fakeTime(void) { return now_; }
static void later(double seconds) { now_ += seconds; }
static void takeClock(const void *inBundle) {
   static const char *const where[4][2] = {{"__DATA", "__la_symbol_ptr"}, {"__DATA_CONST", "__got"}, {"__DATA", "__got"}, {"__DATA_CONST", "__la_symbol_ptr"}};
   void *real = dlsym(RTLD_DEFAULT, "CACurrentMediaTime");
   Dl_info in;
   int taken = 0;
   CHECK(real && dladdr(inBundle, &in), "the bundle's header");
   for (int i = 0; i < 4; ++i) {
      unsigned long size = 0;
      void **p = (void **)getsectiondata((const struct mach_header_64 *)in.dli_fbase, where[i][0], where[i][1], &size);
      for (unsigned long k = 0; p && k < size / sizeof *p; ++k) {
         if (p[k] != real) continue;
         CHECK(!vm_protect(mach_task_self(), (vm_address_t)&p[k], sizeof *p, false, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY), "unprotect");
         p[k] = (void *)fakeTime;
         ++taken;
      }
   }
   CHECK(taken == 1, "CACurrentMediaTime is imported %d times", taken);
}
static void spin(void) { CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, false); }   /* what is due runs, nothing is waited for */
/* an off-screen window gets no display-link ticks, so the test runs the view's refresh itself */
static void pump(void) {
   later(0.005);
   spin();
   if (V) [V performSelector:NSSelectorFromString(@"tick:") withObject:nil];
}
static void flush(void) { PA->flush(P, &none, &out); }
static NSPoint at(CGFloat x, CGFloat y) { return [V convertPoint:NSMakePoint(x, y) toView:nil]; }
static void mouse(NSEventType t, CGFloat x, CGFloat y, NSEventModifierFlags m, int clicks) {
   /* an off-screen window of a background app gets no dispatch from AppKit, so the view takes the event directly */
   NSEvent *e = [NSEvent mouseEventWithType:t location:at(x, y) modifierFlags:m timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:clicks pressure:1];
   if (t == NSEventTypeLeftMouseDown) [V mouseDown:e];
   else if (t == NSEventTypeLeftMouseDragged) [V mouseDragged:e];
   else if (t == NSEventTypeLeftMouseUp) [V mouseUp:e];
   else if (t == NSEventTypeRightMouseDown) [V rightMouseDown:e];
}
static void click(CGFloat x, CGFloat y) { mouse(NSEventTypeLeftMouseDown, x, y, 0, 1); mouse(NSEventTypeLeftMouseUp, x, y, 0, 1); pump(); }
static void dbl(CGFloat x, CGFloat y) { click(x, y); mouse(NSEventTypeLeftMouseDown, x, y, 0, 2); mouse(NSEventTypeLeftMouseUp, x, y, 0, 2); pump(); }
/* A list open in the editor (an LFO's TRIG or WAVE): the control it is on, or -1; where it is; the line lit and the one ticked; a click on line k. */
static int listOn(void) { return [[V valueForKey:@"_list"] intValue]; }
static NSRect listBox(void) { return [[V valueForKey:@"_listBox"] rectValue]; }
static int listRow(void) { return [[V valueForKey:@"_listRow"] intValue]; }
static int listNow(void) { return [[V valueForKey:@"_listNow"] intValue]; }
static void pickLine(int k) { const NSRect b = listBox(); click(NSMidX(b), NSMinY(b) + 18 * k + 9); }
static void right(CGFloat x, CGFloat y) { mouse(NSEventTypeRightMouseDown, x, y, 0, 1); mouse(NSEventTypeRightMouseUp, x, y, 0, 1); pump(); }
static void key(NSEventType t, unsigned short code) {
   NSEvent *e = [NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil characters:@"x" charactersIgnoringModifiers:@"x" isARepeat:NO keyCode:code];
   if (W.firstResponder != V) return;   /* what AppKit does: only the first responder sees keys */
   if (t == NSEventTypeKeyDown) [V keyDown:e]; else [V keyUp:e];
}
static void tap(unsigned short code) { key(NSEventTypeKeyDown, code); key(NSEventTypeKeyUp, code); pump(); }
static CGFloat padx(int i) { return i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8); }
#define PADY 373   /* 329 before the lanes (0.23.0) */
static CGFloat setupX(int w) { return 1224 + 31 + 66 * w; }   /* VEL's and KEY's buttons, side by side under ASSIGN */
#define SETUP_Y (12 + 53 + 29)
#define PATTERN_Y (12 + 53 * 2 + 29)   /* PATTERN's button, under them */
/* knob k of section s */
static CGFloat kx(int s, int k) { return 16 + 240 * s + 6 + (k % 4) * 54 + 27; }
static CGFloat ky(int k) { return 52 + (k / 4) * 106 + 50; }
static void drag(CGFloat x, CGFloat y, CGFloat dy) {
   mouse(NSEventTypeLeftMouseDown, x, y, 0, 1);
   for (int i = 1; i <= 8; ++i) mouse(NSEventTypeLeftMouseDragged, x, y + dy * i / 8, 0, 1);
   mouse(NSEventTypeLeftMouseUp, x, y + dy, 0, 1);
   pump();
}
static Buf save(void) {
   Buf b;
   memset(&b, 0, sizeof b);
   clap_ostream_t os = {&b, w};
   CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->save(P, &os) && (b.n == STATE || (b.n == STATE + 1 && b.d[7] == 8) || b.d[7] == 10 || b.d[7] == 11 || b.d[7] == 12), "save");   /* 8: KEYBOARD CAPTURE kept off; 10: patterns; 11: notes; 12: SUPER's, with its kit memory */
   return b;
}
static Buf made;
static void saveMade(void) { made = save(); }
static double savedv(const Buf *b, int id) { uint64_t u = 0; double v; for (int k = 0; k < 8; ++k) u |= (uint64_t)b->d[8 + 8 * id + k] << (8 * k); memcpy(&v, &u, 8); return v; }
/* the lock as the audio thread has it, a pin's hover included, which a saved state does not hold */
static MtUi *ui_of(void) { return *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_ui"))); }
static int heard(int step, int id) { MtUi *u = ui_of(); return atomic_load(&u->pat[u->cur].lock[step][id]); }   /* the pattern shown */
/* The shown pattern in a saved state: where its FILT trigs (the trig mask before version 11), length and locks are, or NULL for
 * an empty pattern, which a state of more than one pattern leaves out. */
typedef struct { const uint8_t *trig, *length, *locks; } Saved;
static Saved savedPat(const Buf *b) {
   if (b->d[7] < 10) return (Saved){b->d + PAT, b->d + PAT + 8, b->d + LOCKS};
   const BOOL v11 = b->d[7] == 11;
   const int rec = 1 + (v11 ? UI_PAT_BYTES : 10 + UI_STEPS * UI_LOCKS), n = b->d[8 + 8 * NPARAM + 3], cur = V ? ui_of()->cur : 0;
   const uint8_t *q = b->d + 8 + 8 * NPARAM + 4;
   for (int j = 0; j < n; ++j, q += rec)
      if (q[0] == cur) return v11 ? (Saved){q + 1 + 8, q + 1 + 40, q + 1 + 40 + 2 + UI_STEPS * (1 + UI_CHORD)} : (Saved){q + 1, q + 1 + 8, q + 1 + 10};
   return (Saved){NULL, NULL, NULL};
}
/* Trigs on ALL, with no pitch: AMP, FILT, LFO and trigless on these steps, none on the rest. */
static void setTrigs(MtPattern *q, uint64_t m) { for (int k = 0; k < UI_MASKS; ++k) atomic_store(&q->mask[k], k == UI_OFF ? 0 : m); }
/* The shown pattern as states before version 11 held it: its FILT trigs as the old trig, no AMP, NOTE OFF, notes or chords. */
static void oldStyle(void) {
   MtUi *u = ui_of();
   MtPattern *q = &u->pat[u->cur];
   const uint64_t f = atomic_load(&q->mask[UI_FILT]);
   for (int m = 0; m < UI_MASKS; ++m) atomic_store(&q->mask[m], m == UI_AMP || m == UI_OFF ? 0 : f);
   for (int t = 0; t < UI_STEPS; ++t) {
      atomic_store(&q->pitch[t], UI_NO_PITCH);
      for (int c = 0; c < UI_CHORD; ++c) atomic_store(&q->chord[t][c], UI_NO_PITCH);
   }
}
static uint64_t trigs(void) { Buf b = save(); const Saved q = savedPat(&b); uint64_t t = 0; for (int i = 0; q.trig && i < 8; ++i) t |= (uint64_t)q.trig[i] << (8 * i); return t; }
static int lockv(int step, int id) { Buf b = save(); const Saved q = savedPat(&b); return q.locks ? (int8_t)q.locks[step * UI_LOCKS + id] : -1; }
static int length(void) { Buf b = save(); const Saved q = savedPat(&b); return q.length ? q.length[0] : 16; }
static int width(void) { Buf b = save(); const int at = b.d[7] >= 10 ? 8 + 8 * NPARAM : WIDTH; return b.d[at] | b.d[at + 1] << 8; }   /* 10 and 11: after the parameters */
static int speed(void) { Buf b = save(); const Saved q = savedPat(&b); return q.length ? q.length[1] : 0; }
static double val(int id) { double v; PA->get_value(P, (clap_id)id, &v); return v; }
static void shot(const char *dir, const char *name) {
   if (!dir) return;
   pump();
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:V.bounds];
   [V cacheDisplayInRect:V.bounds toBitmapImageRep:rep];
   NSData *png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
   [png writeToFile:[NSString stringWithFormat:@"%s/%s.png", dir, name] atomically:YES];
}

static uint64_t rectHash(NSRect r) {
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
   [V cacheDisplayInRect:r toBitmapImageRep:rep];
   uint64_t h = 0xcbf29ce484222325ULL;
   const uint64_t *d = (const uint64_t *)rep.bitmapData;   /* a row is a whole number of them */
   for (NSInteger i = 0; i < rep.bytesPerRow * rep.pixelsHigh / 8; ++i) { h = (h ^ d[i]) * 0x9e3779b97f4a7c15ULL; h ^= h >> 32; }
   return h;
}
static uint64_t viewHash(void) { return rectHash(NSMakeRect(0, 44, MT_GUI_W - 150, 226)); }   /* the panels: the trig LEDs pulse with time */
/* Pixels of the lock colour in a rect of the view. */
static int amber(NSRect r) {
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
   [V cacheDisplayInRect:r toBitmapImageRep:rep];
   int n = 0;
   for (NSInteger y = 0; y < rep.pixelsHigh; ++y)
      for (NSInteger x = 0; x < rep.pixelsWide; ++x) {
         const unsigned char *q = rep.bitmapData + y * rep.bytesPerRow + x * rep.bitsPerPixel / 8;
         n += q[0] > 180 && q[1] > 100 && q[1] < 210 && q[2] < 110;
      }
   return n;
}
/* Pixels of the host-modulation colour in the knob panels. */
static int violet(void) {
   const NSRect knobs = NSMakeRect(0, 44, MT_GUI_W - 150, 226);
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:knobs];
   [V cacheDisplayInRect:knobs toBitmapImageRep:rep];
   int n = 0;
   const unsigned char *d = rep.bitmapData;
   for (NSInteger y = 0; y < rep.pixelsHigh; ++y)
      for (NSInteger x = 0; x < rep.pixelsWide; ++x) {
         const unsigned char *q = d + y * rep.bytesPerRow + x * rep.bitsPerPixel / 8;
         n += q[2] > 200 && q[0] > 130 && q[0] < 210 && q[1] < 170 && q[2] - q[1] > 70;
      }
   return n;
}
/* How bright the blue MIDI-note line under step i is, 0..1. */
static double noteLine(int i) {
   const NSRect line = NSMakeRect(padx(i) - 15, 399, 30, 3);
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:line];
   [V cacheDisplayInRect:line toBitmapImageRep:rep];
   const unsigned char *q = rep.bitmapData + (rep.pixelsHigh / 2) * rep.bytesPerRow + (rep.pixelsWide / 2) * rep.bitsPerPixel / 8;
   const double b = (q[2] - 24.0) / (255 - 24.0);   /* the window's blue is 0x18 */
   return q[2] > q[0] + 8 && b > 0.01 ? b : 0;
}
/* The colour at a point of the view: red, green, blue. */
static void pixel(CGFloat x, CGFloat y, int c[3]) {
   const NSRect r = NSMakeRect(x - 1, y - 1, 2, 2);
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
   [V cacheDisplayInRect:r toBitmapImageRep:rep];
   const unsigned char *q = rep.bitmapData + (rep.pixelsHigh / 2) * rep.bytesPerRow + (rep.pixelsWide / 2) * rep.bitsPerPixel / 8;
   for (int i = 0; i < 3; ++i) c[i] = q[i];
}
/* Pixels in a rect of the view that are clearly blue. */
static int blue(NSRect r) {
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
   [V cacheDisplayInRect:r toBitmapImageRep:rep];
   int n = 0;
   for (NSInteger y = 0; y < rep.pixelsHigh; ++y)
      for (NSInteger x = 0; x < rep.pixelsWide; ++x) {
         const unsigned char *q = rep.bitmapData + y * rep.bytesPerRow + x * rep.bitsPerPixel / 8;
         n += q[2] > 120 && q[2] > q[0] + 40;
      }
   return n;
}
/* Natural scrolling: macOS gives the other sign and says so, at least on the fingers' and the wheel's own moves. */
static BOOL natural, naturalGlide = YES;
/* A trackpad or wheel event, dy what the fingers or the wheel do, up positive. phase: 1 began, 2 changed, 4 ended, 128 may begin. momentum: 1 begin, 2 continue, 3 end. */
static void scroll(CGFloat x, CGFloat y, int dy, int phase, int momentum, BOOL trackpad) {
   CGEventRef ev = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 1, natural ? -dy : dy);
   CGEventSetIntegerValueField(ev, 137, natural && dy && (!momentum || naturalGlide));   /* isDirectionInvertedFromDevice; it has no public name */
   CGEventSetIntegerValueField(ev, kCGScrollWheelEventIsContinuous, trackpad);
   CGEventSetIntegerValueField(ev, kCGScrollWheelEventScrollPhase, phase);
   CGEventSetIntegerValueField(ev, kCGScrollWheelEventMomentumPhase, momentum);
   CGEventSetFlags(ev, 0);       /* else it carries the modifiers held on the keyboard right now */
   const NSPoint w = at(x, y);   /* an event with no window reports screen points as its window location */
   CGEventSetLocation(ev, CGPointMake(w.x, NSScreen.screens[0].frame.size.height - w.y));
   [V scrollWheel:[NSEvent eventWithCGEvent:ev]];
   CFRelease(ev);
}
static int brightIn(NSRect r) {
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
   [V cacheDisplayInRect:r toBitmapImageRep:rep];
   int n = 0;
   const unsigned char *d = rep.bitmapData;
   for (NSInteger y = 0; y < rep.pixelsHigh; ++y)
      for (NSInteger x = 0; x < rep.pixelsWide; ++x) {
         const unsigned char *q = d + y * rep.bytesPerRow + x * rep.bitsPerPixel / 8;
         n += q[0] > 150 && q[1] > 150 && q[2] > 150;
      }
   return n;
}
/* Whether knob k of section s has the stored value's faint dot at a value 0..127. A little off the
 * value's line, where a needle pointing there, which is thinner, leaves the panel's colour. */
static BOOL ghost(int s, int k, double v) {
   int c[3];
   const double a = (135 + 270 * v / 127) * M_PI / 180;
   pixel(kx(s, k) + 8 * cos(a) - 1.5 * sin(a), ky(k) + 8 * sin(a) + 1.5 * cos(a), c);
   return c[0] > 80 && c[0] < 180 && abs(c[0] - c[2]) < 30;   /* half of the needle's white, on the panel */
}
static NSRect padButton(int i, BOOL paste) { return NSMakeRect(padx(i) + (paste ? 1 : -26), 408, 25, 20); }
static void clickButton(int i, BOOL paste) { const NSRect b = padButton(i, paste); click(NSMidX(b), NSMidY(b)); }
/* Two steps alike: every trig, the pitch, the chord and every lock. */
static BOOL sameStep(int a, int b) {
   MtUi *u = ui_of();
   MtPattern *q = &u->pat[u->cur];
   for (int m = 0; m < UI_MASKS; ++m) if ((atomic_load(&q->mask[m]) >> a & 1) != (atomic_load(&q->mask[m]) >> b & 1)) return NO;
   if (atomic_load(&q->pitch[a]) != atomic_load(&q->pitch[b])) return NO;
   for (int c = 0; c < UI_CHORD; ++c) if (atomic_load(&q->chord[a][c]) != atomic_load(&q->chord[b][c])) return NO;
   for (int i = 0; i < UI_LOCKS; ++i) if (atomic_load(&q->lock[a][i]) != atomic_load(&q->lock[b][i])) return NO;
   return YES;
}
typedef struct { clap_input_events_t api; const clap_event_header_t *e; } One;
static uint32_t one_size(const clap_input_events_t *x) { return ((const One *)x->ctx)->e ? 1 : 0; }
static const clap_event_header_t *one_get(const clap_input_events_t *x, uint32_t i) { (void)i; return ((const One *)x->ctx)->e; }
/* a host's value change, through the parameters' flush */
static void setp(int id, double v) {
   const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)id, NULL, -1, -1, -1, -1, v};
   One in = {{NULL, one_size, one_get}, &e.header};
   in.api.ctx = &in;
   PA->flush(P, &in.api, &out);
}
static float outL[256], outR[256];   /* what it played */
static void process(const clap_event_header_t *e, double beats, bool playing) {
   float *data[2] = {outL, outR};
   One in = {{NULL, one_size, one_get}, e};
   in.api.ctx = &in;
   clap_audio_buffer_t o;
   memset(&o, 0, sizeof o);
   o.data32 = data;
   o.channel_count = 2;
   clap_event_transport_t tr;
   memset(&tr, 0, sizeof tr);
   tr.flags = CLAP_TRANSPORT_HAS_TEMPO | (playing ? CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE : 0);
   tr.tempo = 120;
   tr.song_pos_beats = (clap_beattime)(beats * CLAP_BEATTIME_FACTOR);
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 256;
   pr.steady_time = -1;
   pr.transport = &tr;
   pr.audio_outputs = &o;
   pr.audio_outputs_count = 1;
   pr.in_events = &in.api;
   pr.out_events = &out;
   CHECK(P->process(P, &pr) == CLAP_PROCESS_CONTINUE, "process");
}

/* The parts, each in a process of its own, side by side; the long one in several. Alone: gui_test bundle dir-or-"-" "pin". */
static const struct { const char *name; int shares; } parts[] = {
   {"body", 1},
   {"edges", 7},
   {"effects", 1},
   {"super", 1},
   {"cycles", 1},
   {"pin", 1},
   {"loose pin", 1},
   {"pages", 1},
   {"patterns", 1},
   {"notes", 1},
   {"titles", 1},
   {"knobs", 1},
   {"recording", 1},
   {"keys", 1},
   {"no undo", 1},
   {"Esc", 1}};
enum { PARTS = sizeof parts / sizeof parts[0] };
static const char *only;   /* the part this process runs; in shares, as "edges:3" the fourth of them */
static int ran, shares = 1, share;
static BOOL part(const char *name) {
   const size_t n = strlen(name);
   if (strncmp(only, name, n) || (only[n] && only[n] != ':')) return NO;
   for (int i = 0; i < PARTS && only[n]; ++i) if (!strcmp(parts[i].name, name)) { shares = parts[i].shares; share = atoi(only + n + 1); }
   V = nil;
   drawsLayer = !strcmp(name, "titles") || !strcmp(name, "keys");
   return ++ran;
}
static BOOL mine(int k) { return k % shares == share; }
/* All parts at once: the first failure's line, or PASS. */
static int all(char **argv, const char *dir) {
   extern char **environ;
   enum { MOST = 64 };
   pid_t pid[MOST];
   char name[MOST][40], out[MOST][1100];
   int n = 0, bad = 0;
   char mess[1024];   /* the parts' files, also of those that fail or are ended */
   snprintf(mess, sizeof mess, "%s/mt_gui_parts.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
   CHECK(mkdtemp(mess) && !setenv("TMPDIR", mess, 1), "mkdtemp %s", mess);
   for (int i = 0; i < PARTS; ++i)
      for (int k = 0; k < parts[i].shares; ++k, ++n) {
         snprintf(name[n], sizeof name[n], parts[i].shares > 1 ? "%s:%d" : "%s", parts[i].name, k);
         snprintf(out[n], sizeof out[n], "%s/said.XXXXXX", mess);
         const int fd = mkstemp(out[n]);
         posix_spawn_file_actions_t to;
         posix_spawn_file_actions_init(&to);
         posix_spawn_file_actions_adddup2(&to, fd, 1);
         posix_spawn_file_actions_adddup2(&to, fd, 2);
         char *args[] = {argv[0], argv[1], (char *)(dir ? dir : "-"), name[n], NULL};
         CHECK(fd >= 0 && n < MOST && !posix_spawn(&pid[n], argv[0], &to, NULL, args, environ), "spawn %s", name[n]);
         posix_spawn_file_actions_destroy(&to);
         close(fd);
      }
   for (int left = n; left; --left) {
      int how = 0, i = 0;
      const pid_t who = wait(&how);
      while (i < n && pid[i] != who) ++i;
      CHECK(i < n, "a stranger");
      pid[i] = 0;
      if (how && !bad) {
         NSString *said = [[NSString alloc] initWithData:[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:out[i]]] encoding:NSISOLatin1StringEncoding];
         printf("%s: ", name[i]);
         if (WIFSIGNALED(how)) printf("ended by signal %d\n", WTERMSIG(how));
         puts([[said dataUsingEncoding:NSISOLatin1StringEncoding] length] ? said.UTF8String : "");
         bad = 1;
         for (int k = 0; k < n; ++k) if (pid[k]) kill(pid[k], SIGTERM);   /* the others say nothing more of use */
      }
   }
   [NSFileManager.defaultManager removeItemAtPath:[NSString stringWithUTF8String:mess] error:nil];
   if (!bad) puts("PASS");
   return bad;
}

int main(int argc, char **argv) {
   @autoreleasepool {
   CHECK(argc > 1, "usage");
   const char *dir = argc > 2 && strcmp(argv[2], "-") ? argv[2] : NULL;
   if (argc < 4) return all(argv, dir);
   only = argv[3];
   char home[1024], logs[1100];   /* the editor's log lands here, not in the user's Library */
   snprintf(home, sizeof home, "%s/mt_gui_test.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
   CHECK(mkdtemp(home), "mkdtemp %s", home);
   snprintf(logs, sizeof logs, "mkdir -p '%s/Library/Logs'", home);
   CHECK(!system(logs) && !setenv("HOME", home, 1), "the test's HOME");
   [NSApplication sharedApplication];
   [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];   /* never takes focus or shows on screen */
   __block int activates = 0, fronts = 0;   /* so what would take it is counted, not done */
   if (@available(macOS 14.0, *))
      method_setImplementation(class_getInstanceMethod(NSApplication.class, @selector(activate)), imp_implementationWithBlock(^(id a) { (void)a; ++activates; }));
   method_setImplementation(class_getInstanceMethod(NSApplication.class, @selector(activateIgnoringOtherApps:)),
                            imp_implementationWithBlock(^(id a, BOOL on) { (void)a; activates += on; }));
   method_setImplementation(class_getInstanceMethod(NSWindow.class, @selector(makeKeyAndOrderFront:)), imp_implementationWithBlock(^(id w, id s) { (void)s; fronts += w == W; }));
   char path[1024];
   snprintf(path, sizeof path, "%s/Contents/MacOS/Mono Extra", argv[1]);
   void *lib = dlopen(path, RTLD_NOW);
   CHECK(lib, "dlopen %s", dlerror());
   const clap_plugin_entry_t *entry = dlsym(lib, "clap_entry");
   CHECK(entry && entry->init(path), "entry");
   const clap_plugin_factory_t *f = entry->get_factory("works.reconstruction.monoextra.tracks");
   takeClock(entry);
   SEL sel = @selector(setNeedsDisplayInRect:);
   if (strcmp(only, "body")) @autoreleasepool {   /* the body hooks its own first editor, which must be the first to draw */
      const clap_plugin_t *q = f->create_plugin(f, &plain, "works.reconstruction.monoextra.fmstat");
      CHECK(q && q->init(q), "create");
      const clap_plugin_gui_t *g = q->get_extension(q, CLAP_EXT_GUI);
      NSView *on = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H)];
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)on}};
      CHECK(g->create(q, CLAP_WINDOW_API_COCOA, false) && g->set_parent(q, &pw), "an editor to hook");
      invalidate = (void (*)(id, SEL, NSRect))[NSView instanceMethodForSelector:sel];
      CHECK(class_addMethod(on.subviews.firstObject.class, sel, (IMP)recordInvalidate, method_getTypeEncoding(class_getInstanceMethod([NSView class], sel))), "hook");
      g->destroy(q);
      q->destroy(q);
   }
   if (part("body")) {
   P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
   CHECK(P && P->init(P), "create");
   PA = P->get_extension(P, CLAP_EXT_PARAMS);
   const clap_plugin_gui_t *gui = P->get_extension(P, CLAP_EXT_GUI);
   CHECK(gui && gui->is_api_supported(P, CLAP_WINDOW_API_COCOA, false) && !gui->is_api_supported(P, CLAP_WINDOW_API_COCOA, true), "api");
   CHECK(gui->create(P, CLAP_WINDOW_API_COCOA, false), "create gui");
   uint32_t gw, gh;
   CHECK(gui->get_size(P, &gw, &gh) && gw == MT_GUI_W && gh == MT_GUI_H, "size");
   CHECK(width() == MT_GUI_W, "an opened editor saves its size: %d", width());
   W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, gw, gh) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
   W.releasedWhenClosed = NO;
   clap_window_t cw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
   CHECK(gui->set_parent(P, &cw) && gui->show(P), "parent/show");
   V = W.contentView.subviews.firstObject;
   CHECK(V, "the editor view");
   CHECK(W.firstResponder == V, "the editor opens with the keys");
   /* no font (it closed Bitwig's plug-in host on 2026-11-27) skips the text until a redraw soon after,
      and an exception stays inside drawing; both go to $HOME/Library/Logs/Mono Extra.log */
   {
      Method m = class_getClassMethod(NSFont.class, @selector(monospacedSystemFontOfSize:weight:));
      IMP font = method_getImplementation(m);
      IMP none = imp_implementationWithBlock(^NSFont *(id c, CGFloat s, NSFontWeight w) { (void)c, (void)s, (void)w; return nil; });
      NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:V.bounds];
      const NSRect syn = NSMakeRect(16, 12, 228, 254);
      __block int redraws = 0;
      void (*real)(id, SEL, BOOL) = (void *)[NSView instanceMethodForSelector:@selector(setNeedsDisplay:)];
      IMP counted = imp_implementationWithBlock(^(id v, BOOL on) { redraws += on; real(v, @selector(setNeedsDisplay:), on); });
      CHECK(class_addMethod(V.class, @selector(setNeedsDisplay:), counted, "v@:c"), "setNeedsDisplay:");
      int (^ticked)(void) = ^int(void) { redraws = 0; [V performSelector:NSSelectorFromString(@"tick:") withObject:nil]; return redraws; };
      method_setImplementation(m, imp_implementationWithBlock(^NSFont *(id c, CGFloat s, NSFontWeight w) {
         (void)c, (void)s, (void)w;
         [NSException raise:@"TestFont" format:@"thrown by gui_test"];
         return nil;
      }));
      [V cacheDisplayInRect:V.bounds toBitmapImageRep:rep];
      method_setImplementation(m, none);
      const uint64_t blank = rectHash(syn);
      CHECK(!brightIn(NSMakeRect(110, 17, 74, 22)), "a title with no font");   /* right of its icon */
      CHECK(!ticked(), "redrawn at once");
      later(0.15);
      CHECK(ticked() == 1, "a text left out is not redrawn");
      CHECK(!ticked(), "redrawn twice for one drawing");
      NSCountedSet *asked = [NSCountedSet new];
      method_setImplementation(m, imp_implementationWithBlock(^NSFont *(id c, CGFloat s, NSFontWeight w) {
         [asked addObject:[NSString stringWithFormat:@"%g/%.2f", s, w]];
         return ((NSFont *(*)(id, SEL, CGFloat, NSFontWeight))font)(c, @selector(monospacedSystemFontOfSize:weight:), s, w);
      }));
      const uint64_t whole = rectHash(syn);
      later(0.15);
      ticked();
      for (NSString *k in @[@"9/0.00", @"10/0.00", @"10/0.23", @"15/0.30"])   /* apart by size and by weight */
         CHECK([asked countForObject:k] == 1, "font %s asked for %lu times", k.UTF8String, (unsigned long)[asked countForObject:k]);
      method_setImplementation(m, none);   /* the fonts are kept: what was drawn once draws without asking again */
      CHECK(whole != blank && brightIn(NSMakeRect(110, 17, 74, 22)) > 100 && rectHash(syn) == whole, "the fonts are not kept");
      later(0.15);
      CHECK(!ticked(), "redrawn with no text missing");
      method_setImplementation(m, font);
      method_setImplementation(class_getInstanceMethod(V.class, @selector(setNeedsDisplay:)), (IMP)real);
      NSString *log = [NSString stringWithContentsOfFile:[NSString stringWithFormat:@"%s/Library/Logs/Mono Extra.log", getenv("HOME")]
                                                encoding:NSUTF8StringEncoding error:nil];
      CHECK([log containsString:@"drawText \"MIDI TRIGS\" skipped: font 0x0"] && [log containsString:@"drawRect: TestFont: thrown by gui_test"],
            "the log: %s", log.UTF8String);
   }
   shot(dir, "1_default");

   /* a press on an LFO tab slides across the tabs; leaving them keeps the last */
   mouse(NSEventTypeLeftMouseDown, 976 + 30, 30, 0, 1);
   mouse(NSEventTypeLeftMouseDragged, 976 + 76 + 30, 30, 0, 1);
   mouse(NSEventTypeLeftMouseDragged, 976 + 152 + 30, 30, 0, 1);
   mouse(NSEventTypeLeftMouseDragged, 976 + 152 + 30, 120, 0, 1);
   mouse(NSEventTypeLeftMouseUp, 976 + 152 + 30, 120, 0, 1);
   pump();
   drag(kx(4, 5), ky(5), -25);
   CHECK(val(P_LFO + 16 + 5) > 64 && val(P_LFO + 5) == 64 && val(P_LFO + 8 + 5) == 64, "the slide ends on LFO3: %g", val(P_LFO + 16 + 5));
   mouse(NSEventTypeLeftMouseDown, kx(4, 5), ky(5), 0, 2);   /* double-click: back to the default */
   mouse(NSEventTypeLeftMouseUp, kx(4, 5), ky(5), 0, 2);
   CHECK(val(P_LFO + 16 + 5) == 64, "LFO3 SPD reset");
   click(976 + 30, 30);
   /* turning PAGE redraws DEST, whose name comes from it */
   invalidate = (void (*)(id, SEL, NSRect))[NSView instanceMethodForSelector:sel];
   CHECK(class_addMethod([V class], sel, (IMP)recordInvalidate, method_getTypeEncoding(class_getInstanceMethod([NSView class], sel))), "hook");
   pump();
   ndirty = 0;
   drag(kx(4, 0), ky(0), -40);
   CHECK(val(P_LFO) > 0 && redrawn(kx(4, 1), ky(1)), "PAGE %g redraws DEST", val(P_LFO));
   mouse(NSEventTypeLeftMouseDown, kx(4, 0), ky(0), 0, 2);
   mouse(NSEventTypeLeftMouseUp, kx(4, 0), ky(0), 0, 2);
   CHECK(val(P_LFO) == 0, "PAGE reset");

   /* a click toggles a trig, one undo step */
   undoSteps = 0;
   click(padx(0), PADY);
   CHECK(trigs() == 1, "click sets: %llx", (unsigned long long)trigs());
   CHECK(undoSteps == 1 && !strcmp(undoName, "Trig") && !undoOpen, "the trig's undo: %d %s", undoSteps, undoName);
   click(padx(0), PADY);
   CHECK(trigs() == 0, "click clears");
   /* a long press only shows the step */
   mouse(NSEventTypeLeftMouseDown, padx(2), PADY, 0, 1);
   later(0.3);
   mouse(NSEventTypeLeftMouseUp, padx(2), PADY, 0, 1);
   CHECK(trigs() == 0, "long press leaves the trig");

   /* right-click latches: a drag writes a lock, the kit value stays */
   click(padx(4), PADY);
   right(padx(4), PADY);
   const int filtW = P_FILT + 1;
   const double before = val(filtW);
   undoSteps = 0;
   drag(kx(2, 1), ky(1), 60);
   CHECK(val(filtW) == before, "a lock edit moved the kit value");
   CHECK(undoSteps == 1 && !strcmp(undoName, "Lock FILT WDTH") && !undoOpen, "a lock drag is one undo step: %d %s", undoSteps, undoName);
   CHECK(lockv(4, filtW) >= 0 && lockv(4, filtW) < before, "lock: %d", lockv(4, filtW));
   /* click on an unlocked knob locks it at its value, click again unlocks */
   click(kx(1, 5), ky(5));
   CHECK(lockv(4, P_AMP + 5) == (int)val(P_AMP + 5), "click locks");
   click(kx(1, 5), ky(5));
   CHECK(lockv(4, P_AMP + 5) == -1, "click unlocks");
   click(kx(1, 5), ky(5));
   /* an LFO knob on another tab */
   click(976 + 76 + 30, 30);
   drag(kx(4, 5), ky(5), -25);
   CHECK(lockv(4, P_LFO + 8 + 5) > 64, "LFO2 SPD lock: %d", lockv(4, P_LFO + 8 + 5));
   shot(dir, "2_held_step");
   /* a locked knob keeps the stored value in sight, and follows it when the host moves it */
   CHECK(ghost(2, 1, before) && !ghost(2, 1, lockv(4, filtW)), "FILT WDTH: the dot is not at the stored value %g", before);
   setp(P_LFO + 8 + 5, 20);
   CHECK(ghost(4, 5, 20) && !ghost(4, 5, 64), "LFO2 SPD's dot");
   setp(P_LFO + 8 + 5, 64);
   CHECK(ghost(1, 5, val(P_AMP + 5)), "AMP VOL, locked at its value: the dot shows behind the needle");
   CHECK(!ghost(2, 0, val(P_FILT)) && !ghost(4, 4, val(P_LFO + 8 + 4)), "a dot on a knob with no lock");
   pump();
   ndirty = 0;
   pump();
   CHECK(!redrawn(kx(2, 1), ky(1)), "redrawn with nothing moved");
   setp(filtW, before - 40);
   pump();
   CHECK(redrawn(kx(2, 1), ky(1)) && ghost(2, 1, before - 40) && !ghost(2, 1, before), "the dot stays when the stored value moves");
   setp(filtW, before);
   pump();
   /* several trigs held at once take the same edit */
   right(padx(9), PADY);
   drag(kx(3, 2), ky(2), -40);
   CHECK(lockv(4, P_EFX + 2) >= 0 && lockv(4, P_EFX + 2) == lockv(9, P_EFX + 2), "two held steps");
   CHECK(trigs() == 1 << 4, "a right-click hold adds no trig: %llx", (unsigned long long)trigs());
   right(padx(9), PADY);
   right(padx(4), PADY);
   /* released: a drag is a kit edit again, and one gesture */
   flush(); begins = ends = values = 0;
   const double v0 = val(P_FILT + 2);
   drag(kx(2, 2), ky(2), -30);
   flush();
   CHECK(val(P_FILT + 2) > v0 && lockv(4, P_FILT + 2) == -1, "released hold");
   CHECK(begins == 1 && ends == 1 && values >= 1, "one gesture: %d %d %d", begins, ends, values);
   CHECK(!ghost(2, 1, before) && !ghost(4, 5, val(P_LFO + 8 + 5)), "a dot with no step held");
   shot(dir, "3_steps");

   /* ctrl-click latches too; CLR LOCKS clears only the held step */
   mouse(NSEventTypeLeftMouseDown, padx(4), PADY, NSEventModifierFlagControl, 1);
   mouse(NSEventTypeLeftMouseUp, padx(4), PADY, NSEventModifierFlagControl, 1);
   click(1136 + 30, 359);
   CHECK(lockv(4, filtW) == -1 && lockv(9, P_EFX + 2) >= 0, "CLR LOCKS");
   CHECK(trigs() == 1 << 4, "CLR LOCKS keeps the trig");
   /* closing the window releases the latch */
   gui->hide(P);
   gui->show(P);
   const double v1 = val(P_FILT + 3);
   drag(kx(2, 3), ky(3), -30);
   CHECK(val(P_FILT + 3) > v1 && lockv(4, P_FILT + 3) == -1, "a hold survived hide");

   /* the keyboard is ignored while KEYBOARD CAPTURE is off; it was on until here */
   CHECK(W.firstResponder == V, "hiding lost the keys");
   const NSRect keysRow = NSMakeRect(1224, 12 + 53 * 6, 128, 44);
   click(NSMidX(keysRow), NSMidY(keysRow));
   CHECK(W.firstResponder != V, "first responder with KEYS off");
   tap(18);
   CHECK(trigs() == 1 << 4, "key with capture off");
   click(NSMidX(keysRow), NSMidY(keysRow));
   CHECK(W.firstResponder == V, "first responder after KEYS");
   static const unsigned short codes[16] = {18, 19, 20, 21, 23, 22, 26, 28, 12, 13, 14, 15, 17, 16, 32, 34};
   for (int i = 0; i < 16; ++i) { uint64_t before16 = trigs(); tap(codes[i]); CHECK((trigs() ^ before16) == 1u << i, "key %d", i); tap(codes[i]); }
   /* hold a key, edit, release: a lock, and the trig unchanged */
   key(NSEventTypeKeyDown, 14);    /* E: the eleventh trig, index 10 */
   drag(kx(1, 0), ky(0), -20);
   key(NSEventTypeKeyUp, 14);
   pump();
   CHECK(lockv(10, P_AMP) >= 0 && !(trigs() >> 10 & 1), "key hold lock");
   shot(dir, "4_keys_on");
   /* a key held while the window loses focus is released */
   key(NSEventTypeKeyDown, 15);
   [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
   const double v2 = val(P_AMP + 1);
   drag(kx(1, 1), ky(1), -20);
   CHECK(val(P_AMP + 1) > v2 && lockv(11, P_AMP + 1) == -1, "a key stayed held");
   click(NSMidX(keysRow), NSMidY(keysRow));
   CHECK(W.firstResponder != V, "KEYS off gives the keyboard back");

   /* a drag cut short by closing ends its gesture */
   flush(); begins = ends = 0;
   mouse(NSEventTypeLeftMouseDown, kx(2, 0), ky(0), 0, 1);
   mouse(NSEventTypeLeftMouseDragged, kx(2, 0), ky(0) - 10, 0, 1);
   flush();
   CHECK(begins == 1 && ends == 0, "gesture open");
   gui->hide(P);
   flush();
   CHECK(ends == 1, "gesture ended on hide");
   gui->show(P);
   CHECK(W.firstResponder != V, "showing the editor took the keys with KEYS off");

   /* the window closing releases a latched hold */
   right(padx(7), PADY);
   [NSNotificationCenter.defaultCenter postNotificationName:NSWindowWillCloseNotification object:W];
   const double v3 = val(P_FILT + 4);
   drag(kx(2, 4), ky(4), -30);
   CHECK(val(P_FILT + 4) > v3 && lockv(7, P_FILT + 4) == -1, "a hold survived the window closing");

   /* POLY and the MIDI TRIG switches are ordinary parameters */
   CHECK(val(P_POLY) == 0 && val(P_TRIG_SYN) == 1 && val(P_TRIG_FILT) == 1 && val(P_TRIG_LFO) == 1 && val(P_LOCK_END) == 1, "defaults");
   click(1224 + 64, 12 + 53 * 5 + 28);
   click(936 + 30, 307);
   click(1136 + 38, 307);
   CHECK(val(P_POLY) == 1 && val(P_TRIG_SYN) == 0 && val(P_LOCK_END) == 0, "switches");
   click(1136 + 38, 307);
   CHECK(val(P_LOCK_END) == 1, "NOTE ENDS back on");
   shot(dir, "5_poly");

   /* VEL and KEY SETUP: KIT ASSIGN's KEY VEL and KEY TRK tabs in small windows over the LFO page */
   {
      const CGFloat velX = setupX(0), keyX = setupX(1), velY = SETUP_Y, keyY = SETUP_Y;   /* the SETUP buttons */
      const NSRect vw = NSMakeRect(1214 - 178, 12, 178, 254), kw = NSMakeRect(1214 - 254, 12, 254, 254);
      CGFloat (^ax)(NSRect, int) = ^CGFloat(NSRect w, int k) { return w.origin.x + 8 + 54 * (k % 3) + 27; };
      CGFloat (^ay)(NSRect, int) = ^CGFloat(NSRect w, int k) { return w.origin.y + 42 + 104 * (k / 3) + 50; };
      CHECK(val(P_ASSIGN) == 2 && val(P_ASSIGN + 1) == 5 && val(P_ASSIGN + 2) == 64 && val(P_ASSIGN + 3) == 0 && val(P_ASSIGN + 6) == 1
            && val(P_ASSIGN + 9) == 0 && val(P_LPKEY) == 1 && val(P_HPKEY) == 1, "a cleared kit's VEL and KEY rows");
      double before[NPARAM];
      for (int i = 0; i < NPARAM; ++i) before[i] = val(i);
      /* closed: the LFO knob under where the window opens is the LFO's */
      const int lfoTrig = P_LFO + 2;
      click(976 + 15, 30);                       /* LFO1 */
      drag(kx(4, 2), ky(2), -40);
      CHECK(val(lfoTrig) != before[lfoTrig], "the LFO knob under the window");
      setp(lfoTrig, before[lfoTrig]);
      /* open: the same drag turns VEL 1 DEST, and nothing under the window moves */
      click(velX, velY);
      drag(ax(vw, 1), ay(vw, 1), -60);          /* 7 steps over 200 points */
      CHECK(val(P_ASSIGN + 1) == 7, "VEL 1 DEST dragged up: %g", val(P_ASSIGN + 1));
      CHECK(val(lfoTrig) == before[lfoTrig], "a knob under the open window moved");
      drag(ax(vw, 2), ay(vw, 2), -60);
      CHECK(val(P_ASSIGN + 2) > 64, "VEL 1 ADD up: %g", val(P_ASSIGN + 2));
      char t[CLAP_NAME_SIZE];
      PA->value_to_text(P, P_ASSIGN + 2, 100, t, sizeof t);
      CHECK(!strcmp(t, "+36"), "ADD text %s", t);
      PA->value_to_text(P, P_ASSIGN + 1, 5, t, sizeof t);
      CHECK(!strcmp(t, "VOL"), "DEST text %s", t);
      dbl(ax(vw, 2), ay(vw, 2));
      CHECK(val(P_ASSIGN + 2) == 64, "double-click: ADD back to 0");
      drag(ax(vw, 3), ay(vw, 3), -60);
      CHECK(val(P_ASSIGN + 3) > 0 && val(P_ASSIGN + 3) <= 8, "VEL 2 PAGE: %g", val(P_ASSIGN + 3));
      shot(dir, "12_vel_setup");
      /* a click inside the window but on no control keeps it open; one outside closes it and does nothing else */
      click(vw.origin.x + 10, vw.origin.y + 150);
      drag(ax(vw, 1), ay(vw, 1), 40);
      CHECK(val(P_ASSIGN + 1) < 7, "the window closed on a click inside it");
      const uint64_t tr = trigs();
      click(padx(2), PADY);
      CHECK(trigs() == tr, "the click that closed the window reached a pad");
      drag(kx(4, 2), ky(2), -40);
      CHECK(val(lfoTrig) != before[lfoTrig], "the window stayed open after a click outside");
      setp(lfoTrig, before[lfoTrig]);
      /* KEY: its rows and the HPF and LPF switches; VEL's button switches windows; x closes */
      click(keyX, keyY);
      click(kw.origin.x + 180 + 32, kw.origin.y + 70 + 29);
      CHECK(val(P_HPKEY) == 0 && val(P_LPKEY) == 1, "HPF off");
      click(kw.origin.x + 180 + 32, kw.origin.y + 174 + 29);
      CHECK(val(P_LPKEY) == 0, "LPF off");
      drag(ax(kw, 5), ay(kw, 5), -30);
      CHECK(val(P_ASSIGN + 11) > 64, "KEY 2 ADD");
      shot(dir, "13_key_setup");
      click(velX, velY);
      drag(ax(vw, 2), ay(vw, 2), -30);
      CHECK(val(P_ASSIGN + 2) > 64 && val(P_ASSIGN + 11) > 64, "VEL's button opened VEL");
      click(velX, velY);                           /* its own button closes it */
      drag(kx(4, 2), ky(2), -40);
      CHECK(val(lfoTrig) != before[lfoTrig], "VEL's button did not close VEL");
      click(keyX, keyY);
      click(NSMaxX(kw) - 17, kw.origin.y + 15);  /* x */
      drag(kx(4, 2), ky(2), 40);
      CHECK(val(lfoTrig) == before[lfoTrig], "x did not close KEY");
      for (int i = P_ASSIGN; i < NPARAM; ++i) setp(i, before[i]);
      setp(P_HPKEY, 1); setp(P_LPKEY, 1);
      pump();
   }

   /* a state with locks comes back, and the editor follows */
   Buf saved = save();
   clap_istream_t is = {&saved, r};
   CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is), "load");
   CHECK(lockv(10, P_AMP) >= 0, "loaded lock");

   /* turning a stepped LFO knob with no modulation shows no violet, at any point of the drag */
   click(976 + 15, 30);
   mouse(NSEventTypeLeftMouseDown, kx(4, 3), ky(3), 0, 1);
   for (int i = 1; i <= 40; ++i) {
      mouse(NSEventTypeLeftMouseDragged, kx(4, 3), ky(3) - i * 1.7, 0, 1);
      CHECK(violet() == 0, "violet on an unmodulated stepped knob at drag %d: %d pixels", i, violet());
   }
   mouse(NSEventTypeLeftMouseUp, kx(4, 3), ky(3) - 68, 0, 1);
   CHECK(violet() == 0, "violet after the drag");

   /* a MIDI note on the running pattern draws a line under its step, and it fades */
   {
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      process(NULL, 5.0 / 4, true);
      pump(); pump();
      CHECK(noteLine(5) == 0, "no line before a note");
      clap_event_note_t n = {{sizeof n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 60, 1.0};
      process(&n.header, 5.0 / 4 + 256 * 120.0 / 60 / 44100, true);
      pump(); pump();
      const double bright = noteLine(5);
      CHECK(bright > 0.5, "a note's line: %g", bright);
      CHECK(noteLine(4) == 0 && noteLine(6) == 0, "the line is only under its own step");
      shot(dir, "8_note_line");
      later(0.3);
      pump();
      const double half = noteLine(5);
      CHECK(half > 0 && half < bright, "fading: %g then %g", bright, half);
      later(0.6);
      pump();
      CHECK(noteLine(5) == 0, "faded out");
      n.header.type = CLAP_EVENT_NOTE_OFF;
      process(&n.header, 0, false);
      P->stop_processing(P);
      P->deactivate(P);
   }

   /* modulation and a sounding lock: rings move, the kit value and the needle do not */
   {
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      const double base = val(P_FILT);
      const uint64_t clean = viewHash();
      clap_event_param_mod_t m = {{sizeof m, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_MOD, 0}, P_FILT, NULL, -1, -1, -1, -1, 30.0};
      process(&m.header, 0, false);
      pump(); pump();
      CHECK(val(P_FILT) == base, "modulation moved the base");
      CHECK(viewHash() != clean, "no modulation ring");
      shot(dir, "6_modulated");
      process(NULL, 9.0 / 4, true);          /* the playhead on the tenth step, which locks EFX SRR */
      pump(); pump();
      shot(dir, "7_playing");
      process(NULL, 0, false);               /* stop: the lock returns to the kit */
      m.amount = 0;
      process(&m.header, 0, false);
      pump(); pump();
      CHECK(viewHash() == clean, "the rings must clear");
      P->stop_processing(P);
      P->deactivate(P);
   }

   /* the LFO graphs: a running LFO's dot redraws its tab; a still one, or one too fast to follow, does not */
   {
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      static const struct { int id; double v, back; } set[] = {
         {P_LFO + 5, 127, 64}, {P_LFO + 4, 1, 0}, {P_LFO + 8 + 5, 0, 64}, {P_LFO + 16 + 5, 127, 64}, {P_LFO + 16 + 4, 6, 0},
         {P_LFO + 16 + 7, 100, 0}};
      for (unsigned i = 0; i < sizeof set / sizeof set[0]; ++i) {
         clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)set[i].id, NULL, -1, -1, -1, -1, set[i].v};
         process(&e.header, 0, false);
      }
      for (int i = 0; i < 20; ++i) { process(NULL, 0, false); later(0.03); pump(); }   /* the fades settle */
      ndirty = 0;
      for (int i = 0; i < 20; ++i) { process(NULL, 0, false); pump(); }
      CHECK(redrawn(976 + 38, 30) && !redrawn(976 + 76 + 38, 30) && !redrawn(976 + 152 + 38, 30), "LFO tab redraws: %d %d %d",
            redrawn(976 + 38, 30), redrawn(976 + 76 + 38, 30), redrawn(976 + 152 + 38, 30));
      later(0.02);   /* it fades in 0.3 s, not at once */
      CHECK(blue(NSMakeRect(1018, 18, 30, 24)) > 0, "LFO1's dot trails a blue plume");
      int peak[3];
      pixel(1172 + 6.5, 30 - 6.5, peak);   /* LFO3, too fast to follow: its whole wave pink (TRI's peak) */
      CHECK(peak[0] > 200 && peak[1] < 150 && peak[2] > 110, "LFO3's wave: %d %d %d", peak[0], peak[1], peak[2]);
      for (unsigned i = 0; i < sizeof set / sizeof set[0]; ++i) {
         clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)set[i].id, NULL, -1, -1, -1, -1, set[i].back};
         process(&e.header, 0, false);
      }
      P->stop_processing(P);
      P->deactivate(P);
   }

   /* INTL 6 at 120 BPM. One 1 Hz square, a stationary square, a fast
    * square. A trig opens all three gates for about a quarter second. */
   {
      MtUi *ui = ui_of();
      double before[24];
      for (int i = 0; i < 24; ++i) before[i] = val(P_LFO + i);
      for (int l = 0; l < 3; ++l) {
         const int id = P_LFO + l * 8;
         setp(id + 2, 1); setp(id + 3, 4); setp(id + 4, l == 2 ? 6 : 2);
         setp(id + 5, l == 1 ? 0 : 64); setp(id + 6, 6); setp(id + 7, 64);
      }
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate INTL");
      clap_event_note_t n = {{sizeof n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 60, 1.0};
      process(&n.header, 0, false);
      for (int i = 0; i < 10; ++i) { process(NULL, 0, false); later(0.06); pump(); }
      int (^red)(int, double, double) = ^int(int l, double x, double y) {
         int c[3]; pixel(1020 + 76 * l + x * 26, 30 - 6.5 * y, c); return c[0];
      };
      CHECK(red(0, .38, 1) < 120 && red(0, .38, 0) > 125 && red(0, .62, -1) > 145 &&
            red(0, .88, -1) < 120 && red(0, .88, 0) > 125, "INTL gaps across one cycle");
      CHECK(red(0, .08, 1) > 145 && red(0, .08, .68) < 120, "INTL contour without a dot");
      CHECK(red(1, .08, 1) > 150 && red(1, .3, 1) < 120 && red(2, .3, 1) > 160, "INTL opens on a trig");
      ndirty = 0;
      for (int i = 0; i < 50; ++i) process(NULL, 0, false);
      pump();
      const double x = atomic_load(&ui->lfo_pos[0]) / 8388608.0;
      CHECK(x > .3 && x < .4 && red(0, .07, 0) > 125 && red(0, .28, -1) > 145 && red(0, .76, 1) > 145 &&
            red(0, x, 0) < 120 && red(0, .62, -1) < 120, "INTL moves the cut wave left, phase %.3f", x);
      CHECK(redrawn(1096, 30) && redrawn(1172, 30) && red(1, .3, 1) > 150 && red(2, .3, 1) < 120 &&
            red(1, .07, 0) > 125 && red(2, .3, 0) > 125, "INTL moves across a stopped wave and gates a fast one");
      clap_event_param_mod_t m = {{sizeof m, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_MOD, 0}, P_LFO + 6, NULL, -1, -1, -1, -1, -6};
      process(&m.header, 0, false); pump();
      CHECK(red(0, x, 1) > 220 && red(0, .88, -1) > 145 && red(0, .88, 0) < 120, "host modulation to INTL 0 restores the wave");
      m.amount = 121; process(&m.header, 0, false); pump();
      for (int k = 0; k < 5; ++k)
         CHECK(red(0, .05 + k * .2, 1) > 125 && red(0, .15 + k * .2, 1) < 120 &&
               red(0, .15 + k * .2, 0) > 125, "INTL 127 pulse %d", k);
      m.amount = 0; process(&m.header, 0, false);
      n.header.type = CLAP_EVENT_NOTE_OFF; process(&n.header, 0, false);
      /* At exactly 4 Hz the fixed-point increments alternate across the
       * threshold. The square must stay pinned while INTL 1 stays open. */
      setp(P_LFO + 4, 4); setp(P_LFO + 6, 1);
      n.header.type = CLAP_EVENT_NOTE_ON; process(&n.header, 0, false);
      for (int i = 0; i < 48; ++i) {
         process(NULL, 0, false); pump();
         if (i > 8) CHECK(red(0, .25, 1) > 145 && red(0, .75, -1) > 145, "INTL phase jump at 4 Hz, block %d", i);
      }
      n.header.type = CLAP_EVENT_NOTE_OFF; process(&n.header, 0, false);

      /* HALF stops on the last rising sample. The dot stays there even
       * when the ramp was fast enough to hide the dot while running. */
      for (int l = 0; l < 3; ++l) {
         const int id = P_LFO + 8 * l;
         setp(id + 2, 4); setp(id + 3, l == 1 ? 9 : 8);
         setp(id + 4, l == 2 ? 6 : 2); setp(id + 5, 64); setp(id + 6, 0);
      }
      n.header.type = CLAP_EVENT_NOTE_ON; process(&n.header, 0, false);
      for (int i = 0; i < 180; ++i) { process(NULL, 0, false); if (i % 6 == 5) { later(.035); pump(); } }
      for (int l = 0; l < 3; ++l) {
         const int y = l == 1 ? -1 : 1;
         CHECK(atomic_load(&ui->lfo_pos[l]) == 0x400000 && red(l, .5, y) > 230 && red(l, .5, y * .77) > 220,
               "LFO%d HALF dot stops at the ramp tip", l + 1);
         CHECK(red(l, .25, y * .5) > 145 && red(l, .8, 0) > 145 && red(l, .8, y) < 120,
               "LFO%d HALF keeps the original ramp and zero tail", l + 1);
      }
      setp(P_LFO + 2, 3);   /* ONE passes the peak and drops to zero */
      for (int i = 0; i < 100; ++i) process(NULL, 0, false);
      pump();
      CHECK(atomic_load(&ui->lfo_pos[0]) == 0x800000 && red(0, .8, 0) > 145 && red(0, .8, 1) < 120,
            "ONE ramp returns to zero after the midpoint");
      n.header.type = CLAP_EVENT_NOTE_OFF; process(&n.header, 0, false);
      P->stop_processing(P); P->deactivate(P);
      for (int i = 0; i < 24; ++i) setp(P_LFO + i, before[i]);
   }

   /* HOLD: a dot where the trig sampled LFO2, which stays while the LFO runs on; POLY: one for each voice holding a key */
   {
      MtUi *ui = *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable([V class], "_ui")));
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      enum { TRIG = P_LFO + 8 + 2, MULT = P_LFO + 8 + 4, SPD = P_LFO + 8 + 5, DPTH = P_LFO + 8 + 7 };
      static const struct { int id; double v, back; } set[] = {{TRIG, 2, 0}, {SPD, 127, 64}, {MULT, 1, 0}, {DPTH, 100, 0}, {P_POLY, 1, 0}};
      void (^param)(int, int) = ^(int i, int back) {
         clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)set[i].id, NULL, -1, -1, -1, -1, back ? set[i].back : set[i].v};
         process(&e.header, 0, false);
      };
      void (^note)(int, int) = ^(int key, int on) {
         clap_event_note_t n = {{sizeof n, 0, CLAP_CORE_EVENT_SPACE_ID, on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF, 0}, -1, 0, 0, (int16_t)key, 1.0};
         process(&n.header, 0, false);
      };
      void (^run)(int) = ^(int n) { for (int i = 0; i < n; ++i) process(NULL, 0, false); pump(); };
      int32_t (^hpos)(int) = ^(int i) { return atomic_load(&ui->lfo_hold_pos[1][i]); };
      BOOL (^lit)(int) = ^BOOL(int i) {   /* the held value's dot: VALUE, brighter than the wave's TEXT */
         int c[3];
         pixel(976 + 76 + 75 - 31 + fmin(hpos(i) / 8388608.0, 0.9999) * 26, 30 - atomic_load(&ui->lfo_hold_val[1][i]) / 8388608.0 * 6.5, c);
         return c[0] > 230 && c[1] > 230 && c[2] > 230;
      };
      for (int i = 0; i < 4; ++i) param(i, 0);
      run(20);
      note(60, 1);
      run(4);
      const int32_t held = hpos(0);
      CHECK(atomic_load(&ui->lfo_mode[1]) == 2 && atomic_load(&ui->lfo_holds) == 1 && held >= 0, "LFO2 in HOLD after a note: mode %d, %d held at %d",
            atomic_load(&ui->lfo_mode[1]), atomic_load(&ui->lfo_holds), held);
      const int32_t ran = atomic_load(&ui->lfo_pos[1]);
      run(60);
      CHECK(hpos(0) == held && atomic_load(&ui->lfo_pos[1]) != ran, "HOLD: the sample stays (%d, was %d), the LFO runs on", hpos(0), held);
      CHECK(lit(0), "HOLD: no dot where the trig sampled LFO2");
      const double x = atomic_load(&ui->lfo_pos[1]) / 8388608.0;   /* where it runs now, on TRI: a ring there, not a dot */
      int c[3];
      pixel(976 + 76 + 75 - 31 + x * 26, 30 - (x <= 0.25 ? 4 * x : x > 0.75 ? 4 * x - 4 : 2 - 4 * x) * 6.5, c);
      CHECK(c[0] <= 230, "HOLD: a dot where the LFO runs: %d %d %d", c[0], c[1], c[2]);
      shot(dir, "17_lfo_hold");
      note(60, 0);
      setp(P_LFO + 8 + 6, 3);
      param(4, 0);   /* POLY: two voices, trigged a third of a cycle apart */
      run(4);
      note(60, 1);
      run(60);
      note(64, 1);
      run(4);
      CHECK(atomic_load(&ui->lfo_holds) == 2 && hpos(0) >= 0 && hpos(1) >= 0 && abs(hpos(0) - hpos(1)) > 0x200000,
            "POLY: %d held, at %d and %d", atomic_load(&ui->lfo_holds), hpos(0), hpos(1));
      CHECK(!lit(0) && !lit(1), "HOLD with INTL should have no dots");
      shot(dir, "18_lfo_hold_poly");
      /* The older voice reaches its first closed interval before the newer one. */
      const int32_t newer = atomic_load(&ui->lfo_hold_val[1][0]), older = atomic_load(&ui->lfo_hold_val[1][1]);
      run(30);
      CHECK(newer && older && atomic_load(&ui->lfo_hold_val[1][0]) == newer && atomic_load(&ui->lfo_hold_val[1][1]) == older &&
            !(atomic_load(&ui->lfo_intl[1][0]) >> 63) && (atomic_load(&ui->lfo_intl[1][1]) >> 63),
            "HOLD through INTL: independent gates on the two voices");
      /* Each voice has its own pulse train. The first is bright and the older one dimmer. */
      int (^level)(double, int32_t) = ^int(double at, int32_t h) {
         int rgb[3]; pixel(1096 + 26 * at, 30 - 6.5 * h / 8388608.0, rgb); return rgb[0];
      };
      CHECK(level(.15, newer) > 145 && level(.45, newer) < 120 && level(.15, older) < 80 && level(.65, older) > 80,
            "HOLD traces: %d %d, %d %d", level(.15, newer), level(.45, newer), level(.15, older), level(.65, older));
      setp(P_LFO + 8 + 6, 0); run(2);
      CHECK(atomic_load(&ui->lfo_hold_val[1][1]) == older && lit(1), "INTL off restores the older voice's held sample");
      note(64, 0);
      run(4);
      CHECK(atomic_load(&ui->lfo_holds) == 1, "POLY: keys up, %d held", atomic_load(&ui->lfo_holds));
      note(60, 0);
      for (int i = 4; i >= 0; --i) param(i, 1);
      P->stop_processing(P);
      P->deactivate(P);
   }

   /* up turns clockwise, natural scrolling or not: by a wheel and by fingers, their glide too, a knob, a slider and LEN */
   for (int k = 0; k < 2 * 2 * 2 * 3; ++k) {
      const BOOL trackpad = (k & 1) != 0;
      const int what = k / 8, dir = k & 4 ? -1 : 1;
      natural = NO;
      dbl(960, 359);
      for (int n = 0; n < 40 && length() > 8; ++n) scroll(960, 359, -16, 0, 0, NO);   /* on page 1 whatever comes: a longer pattern would fill page 2 */
      CHECK(length() == 8, "scrolled down to %d steps", length());
      natural = (k & 2) != 0;
      const CGFloat x = what == 0 ? kx(1, 5) : what == 1 ? 1288 : 960, y = what == 0 ? ky(5) : what == 1 ? 12 + 24 : 359;
      double (^now)(void) = ^double { return what == 0 ? val(P_AMP + 5) : what == 1 ? val(P_LEVEL) : length(); };
      setp(P_AMP + 5, 64); setp(P_LEVEL, 64);
      const int far = what < 2 ? 20 : trackpad ? 3 : 1;   /* a notch is 8 points */
      double at0 = now();
      for (int i = 0; i < 12; ++i) scroll(x, y, far * dir, !trackpad ? 0 : i ? 2 : 1, 0, trackpad);
      CHECK((now() - at0) * dir > 0.9, "%s %s, natural %d, control %d: %g -> %g", trackpad ? "fingers" : "a wheel", dir > 0 ? "up" : "down", natural, what, at0, now());
      if (trackpad)
         for (int glide = 0; glide < 2; ++glide) {   /* whether or not the glide's events say it */
            naturalGlide = glide;
            scroll(x, y, 0, 4, 0, YES);
            at0 = now();
            for (int i = 0; i < 8; ++i) scroll(x, y, far * dir, 0, i ? 2 : 1, YES);
            CHECK((now() - at0) * dir > 0.9, "a glide %s, natural %d, control %d, said so %d: %g -> %g", dir > 0 ? "up" : "down", natural, what, glide, at0, now());
            scroll(x, y, 0, 0, 3, YES);
         }
      naturalGlide = YES;
      later(0.3);
      pump();
      flush();
   }
   dbl(960, 359);
   CHECK(length() == 16, "16 steps");
   setp(P_AMP + 5, 64); setp(P_LEVEL, 100);
   flush();
   natural = NO;

   /* a scroll belongs to the trigs held when it began */
   click(NSMidX(keysRow), NSMidY(keysRow));
   CHECK(W.firstResponder == V, "KEYS on");
   {
      const CGFloat x = kx(3, 0), y = ky(0);
      const int id = P_EFX;
      const double kit = val(id);
      key(NSEventTypeKeyDown, 17);               /* T: index 12 */
      scroll(x, y, 0, 128, 0, YES);
      CHECK(lockv(12, id) == -1, "a finger landing writes nothing");
      scroll(x, y, 6, 1, 0, YES);
      for (int i = 0; i < 4; ++i) scroll(x, y, 6, 2, 0, YES);
      const int locked = lockv(12, id);
      CHECK(locked > (int)kit && val(id) == kit, "a scroll while held edits the lock: %d", locked);
      scroll(x, y, 0, 4, 0, YES);
      CHECK(lockv(12, id) == locked, "a gesture's end moved the lock");
      key(NSEventTypeKeyUp, 17);
      pump();
      for (int i = 0; i < 12; ++i) scroll(x, y, 6, 0, i ? 2 : 1, YES);
      scroll(x, y, 0, 0, 3, YES);
      CHECK(val(id) == kit, "momentum after the key moved the kit value: %g -> %g", kit, val(id));
      CHECK(lockv(12, id) == locked, "momentum after the key moved the lock");
      CHECK(!(trigs() >> 12 & 1), "a key used for an edit must not toggle its trig");
      /* the fingers still down when the key is released */
      key(NSEventTypeKeyDown, 17);
      scroll(x, y, 4, 1, 0, YES);
      const int l2 = lockv(12, id);
      key(NSEventTypeKeyUp, 17);
      for (int i = 0; i < 6; ++i) scroll(x, y, 6, 2, 0, YES);
      CHECK(val(id) == kit && lockv(12, id) == l2, "a scroll kept going after its key");
      scroll(x, y, 0, 4, 0, YES);
      /* the next gesture is a normal kit edit */
      flush(); begins = ends = 0;
      scroll(x, y, 6, 1, 0, YES);
      scroll(x, y, 6, 2, 0, YES);
      CHECK(val(id) > kit && lockv(12, id) == l2, "a new scroll must move the kit value");
      const double moved = val(id);
      scroll(x, y, 0, 4, 0, YES);
      /* a kit scroll's momentum must not become a lock when a key goes down */
      key(NSEventTypeKeyDown, 16);               /* Y: index 13 */
      for (int i = 0; i < 6; ++i) scroll(x, y, 6, 0, i ? 2 : 1, YES);
      key(NSEventTypeKeyUp, 16);
      CHECK(val(id) == moved && lockv(13, id) == -1, "momentum spilled into a lock");
      scroll(x, y, 0, 0, 3, YES);
      later(0.3);
      pump();
      pump(); flush();
      CHECK(begins == 1 && ends == 1, "one scroll, one gesture: %d %d", begins, ends);

      /* a wheel has no phases: a pause ends its scroll */
      const CGFloat x2 = kx(3, 1), y2 = ky(1);   /* 10 pixels is one line, a wheel's notch: one step on 0-127 */
      const double kit2 = val(P_EFX + 1);
      key(NSEventTypeKeyDown, 32);               /* U: index 14 */
      scroll(x2, y2, 10, 0, 0, NO);
      const int l3 = lockv(14, P_EFX + 1);
      CHECK(l3 > (int)kit2, "a wheel click on a held trig: %d", l3);
      key(NSEventTypeKeyUp, 32);
      scroll(x2, y2, 10, 0, 0, NO);
      CHECK(val(P_EFX + 1) == kit2 && lockv(14, P_EFX + 1) == l3, "a wheel kept going after its key");
      later(0.3);
      pump();
      scroll(x2, y2, 10, 0, 0, NO);
      CHECK(val(P_EFX + 1) > kit2, "a wheel after a pause edits the kit value");
      later(0.3);
      pump();
      pump();

      /* a drag stops too */
      const CGFloat x3 = kx(3, 2), y3 = ky(2);
      const double kit3 = val(P_EFX + 2);
      key(NSEventTypeKeyDown, 34);               /* I: index 15 */
      mouse(NSEventTypeLeftMouseDown, x3, y3, 0, 1);
      mouse(NSEventTypeLeftMouseDragged, x3, y3 - 20, 0, 1);
      const int l4 = lockv(15, P_EFX + 2);
      CHECK(l4 >= 0, "a drag on a held trig");
      key(NSEventTypeKeyUp, 34);
      mouse(NSEventTypeLeftMouseDragged, x3, y3 - 50, 0, 1);
      mouse(NSEventTypeLeftMouseUp, x3, y3 - 50, 0, 1);
      pump();
      CHECK(val(P_EFX + 2) == kit3 && lockv(15, P_EFX + 2) == l4, "a drag kept going after its key");
      /* a key pressed during a lock drag does not receive the rest of it */
      key(NSEventTypeKeyDown, 34);
      mouse(NSEventTypeLeftMouseDown, x3, y3, 0, 1);
      mouse(NSEventTypeLeftMouseDragged, x3, y3 - 10, 0, 1);
      const int l5 = lockv(15, P_EFX + 2);
      key(NSEventTypeKeyDown, 32);
      mouse(NSEventTypeLeftMouseDragged, x3, y3 - 40, 0, 1);
      mouse(NSEventTypeLeftMouseUp, x3, y3 - 40, 0, 1);
      key(NSEventTypeKeyUp, 32);
      key(NSEventTypeKeyUp, 34);
      pump();
      CHECK(lockv(14, P_EFX + 2) == -1 && lockv(15, P_EFX + 2) == l5, "a lock drag spread to a key pressed during it");
      /* a kit drag stops when a key goes down */
      const double k4 = val(P_EFX + 2);
      mouse(NSEventTypeLeftMouseDown, x3, y3, 0, 1);
      mouse(NSEventTypeLeftMouseDragged, x3, y3 - 10, 0, 1);
      const double k5 = val(P_EFX + 2);
      key(NSEventTypeKeyDown, 32);
      mouse(NSEventTypeLeftMouseDragged, x3, y3 - 40, 0, 1);
      mouse(NSEventTypeLeftMouseUp, x3, y3 - 40, 0, 1);
      key(NSEventTypeKeyUp, 32);
      pump();
      CHECK(k5 > k4 && val(P_EFX + 2) == k5 && lockv(14, P_EFX + 2) == -1, "a kit drag kept going after a key went down");
   }
   click(NSMidX(keysRow), NSMidY(keysRow));

   /* CPY and PST */
   {
      const double kitW = val(P_FILT);
      /* not selected: no buttons */
      const uint64_t t0 = trigs();
      clickButton(1, YES);
      clickButton(1, NO);
      CHECK(trigs() == t0, "buttons on an unselected trig");
      CHECK(brightIn(padButton(1, NO)) == 0, "no buttons drawn on an unselected trig");
      /* an empty step: both gray, and PST does nothing */
      right(padx(0), PADY);
      const int grayCopy = brightIn(padButton(0, NO)), grayPaste = brightIn(padButton(0, YES));
      clickButton(0, NO);
      clickButton(0, YES);
      CHECK(brightIn(padButton(0, YES)) == grayPaste, "copying an empty step must not enable PST");
      right(padx(0), PADY);
      /* a step with a trig and two locks */
      right(padx(1), PADY);
      click(padx(1), PADY);
      drag(kx(2, 0), ky(0), -30);
      drag(kx(1, 7), ky(7), -20);
      CHECK((trigs() >> 1 & 1) && lockv(1, P_FILT) >= 0 && lockv(1, P_AMP + 7) >= 0, "the source step");
      CHECK(brightIn(padButton(1, NO)) > grayCopy + 20, "CPY lit on a step with content");
      CHECK(brightIn(padButton(1, YES)) == grayPaste, "PST gray with nothing copied");
      shot(dir, "9_nothing_to_paste");
      clickButton(1, NO);
      CHECK(brightIn(padButton(1, YES)) > grayPaste + 20, "PST lit after a copy");
      right(padx(1), PADY);
      /* paste replaces the target's trig and locks */
      right(padx(3), PADY);
      drag(kx(3, 3), ky(3), -25);
      CHECK(lockv(3, P_EFX + 3) >= 0, "the target's old lock");
      clickButton(3, YES);
      CHECK(sameStep(1, 3), "paste must copy the trig and every lock");
      CHECK(lockv(3, P_EFX + 3) == -1, "paste must replace old locks");
      CHECK(val(P_FILT) == kitW, "paste moved a kit value");
      shot(dir, "10_pasted");
      right(padx(3), PADY);
      /* an empty step's CPY leaves the clipboard alone */
      right(padx(0), PADY);
      clickButton(0, NO);
      right(padx(0), PADY);
      right(padx(5), PADY);
      clickButton(5, YES);
      CHECK(sameStep(1, 5), "an empty step's CPY replaced the clipboard");
      right(padx(5), PADY);
      /* a trigless source clears the target's trig */
      right(padx(9), PADY);
      CHECK(!(trigs() >> 9 & 1) && lockv(9, P_EFX + 2) >= 0, "the trigless step");
      clickButton(9, NO);
      right(padx(9), PADY);
      right(padx(5), PADY);
      clickButton(5, YES);
      CHECK(sameStep(9, 5) && !(trigs() >> 5 & 1), "a trigless paste");
      right(padx(5), PADY);
      /* held with a key: the button works, and releasing the key is not a tap */
      click(NSMidX(keysRow), NSMidY(keysRow));
      const uint64_t t1 = trigs();
      key(NSEventTypeKeyDown, 23);               /* 5: index 4 */
      later(0.3);
      pump();
      clickButton(4, NO);
      key(NSEventTypeKeyUp, 23);
      pump();
      CHECK(trigs() == t1, "releasing a key after CPY toggled its trig");
      key(NSEventTypeKeyDown, 21);               /* 4: index 3 */
      later(0.3);
      pump();
      clickButton(3, YES);
      key(NSEventTypeKeyUp, 21);
      pump();
      CHECK(sameStep(4, 3), "paste under a held key");
      /* a key pressed on a latched trig, CPY clicked at once: releasing the key is still no tap */
      right(padx(4), PADY);
      const uint64_t t2 = trigs();
      key(NSEventTypeKeyDown, 23);
      clickButton(4, NO);
      key(NSEventTypeKeyUp, 23);
      pump();
      CHECK(trigs() == t2, "a quick key release after CPY toggled the trig");
      right(padx(4), PADY);
      /* a quick tap never shows the buttons */
      key(NSEventTypeKeyDown, 19);               /* 2: index 1 */
      pump();
      CHECK(brightIn(padButton(1, NO)) == 0, "buttons during a tap");
      key(NSEventTypeKeyUp, 19);
      key(NSEventTypeKeyDown, 19); key(NSEventTypeKeyUp, 19);
      pump();
      click(NSMidX(keysRow), NSMidY(keysRow));
      /* the clipboard survives closing the window */
      gui->hide(P);
      gui->show(P);
      right(padx(6), PADY);
      clickButton(6, YES);
      CHECK(sameStep(4, 6), "the clipboard after reopening");
      right(padx(6), PADY);
   }

   /* SCALE: LEN, the speed, the pages */
   {
#define SCALEY 359
      const CGFloat lenx = 960, spdx = 1007;
      CGFloat (^pagex)(int) = ^CGFloat(int k) { return 1041 + 24 * k; };
      CHECK(length() == 16 && speed() == 0, "16 steps at 1X: %d %d", length(), speed());
      for (int i = 1; i <= 4; ++i) { click(spdx, SCALEY); CHECK(speed() == (i & 3), "speed %d", speed()); }
      /* page 2 is past the end: clicking it makes 32 steps, page 1 copied into it, and the pads show it */
      click(pagex(1), SCALEY);
      CHECK(length() == 32, "page 2 extends to 32: %d", length());
      for (int t = 0; t < 16; ++t) CHECK(sameStep(t, 16 + t), "page 2 step %d is page 1's", t);
      const uint64_t t3 = trigs();
      click(padx(5), PADY);
      CHECK(trigs() == (t3 ^ 1ull << 21), "pad 6 on page 2 is step 22");
      click(pagex(0), SCALEY);
      click(padx(5), PADY);
      CHECK(trigs() == (t3 ^ 1ull << 21 ^ 1ull << 5), "pad 6 on page 1 is step 6");
      click(padx(5), PADY);
      /* page 3: steps 33-48 come from page 1; page 2, no longer empty, is kept */
      click(pagex(2), SCALEY);
      CHECK(length() == 48, "48 steps");
      for (int t = 0; t < 16; ++t) CHECK(sameStep(t, 32 + t), "page 3 step %d is page 1's", t);
      CHECK(trigs() >> 21 & 1 ^ (t3 >> 21 & 1), "page 2 kept its own trig");
      /* page 4 comes from page 2 */
      click(pagex(3), SCALEY);
      CHECK(length() == 64, "64 steps");
      for (int t = 0; t < 16; ++t) CHECK(sameStep(16 + t, 48 + t), "page 4 step %d is page 2's", t);
      /* LEN: a drag down shortens; past page 4's start the pads go back to page 1 */
      drag(lenx, SCALEY, 40);
      const int l1 = length();
      CHECK(l1 < 64 && l1 >= 48, "LEN drag: %d", l1);
      drag(lenx, SCALEY, 100);
      CHECK(length() < 48, "LEN drag further: %d", length());
      pump();
      const uint64_t t4 = trigs();
      click(padx(2), PADY);
      CHECK(trigs() == (t4 ^ 1ull << 2), "back on page 1 after the pattern got shorter");
      click(padx(2), PADY);
      /* growing again over pages that hold steps copies nothing */
      const Buf before = save();
      drag(lenx, SCALEY, -200);
      CHECK(length() == 64, "LEN drag up: %d", length());
      const Buf after = save();
      const Saved was = savedPat(&before), now = savedPat(&after);
      CHECK(was.locks && now.locks && !memcmp(was.locks, now.locks, UI_STEPS * UI_LOCKS) && trigs() == t4, "full pages were overwritten");
      mouse(NSEventTypeLeftMouseDown, lenx, SCALEY, 0, 2);
      mouse(NSEventTypeLeftMouseUp, lenx, SCALEY, 0, 2);
      pump();
      CHECK(length() == 16, "double-click LEN: %d", length());
      /* a latched trig is let go when the page changes: the next knob turn is the kit's */
      click(pagex(2), SCALEY);
      click(pagex(0), SCALEY);
      right(padx(3), PADY);
      click(pagex(1), SCALEY);
      const double kit = val(P_FILT + 2);
      drag(kx(2, 2), ky(2), -30);
      CHECK(val(P_FILT + 2) > kit && lockv(3, P_FILT + 2) == -1 && lockv(19, P_FILT + 2) == -1, "a latch survived the page change");
      /* 40 steps; the playing page's button carries the playhead, here step 39 on page 3 */
      click(pagex(2), SCALEY);
      drag(lenx, SCALEY, 26);
      CHECK(length() == 40, "LEN 40: %d", length());
      click(pagex(0), SCALEY);
      const NSRect page3 = NSMakeRect(pagex(2) - 11, 346, 22, 26);
      const int still = brightIn(page3);
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      process(NULL, 38 / 4.0, true);
      pump(); pump();
      CHECK(brightIn(page3) > still, "no playhead on page 3: %d %d", brightIn(page3), still);
      click(pagex(2), SCALEY);
      shot(dir, "11_pages");
      process(NULL, 0, false);
      P->stop_processing(P);
      P->deactivate(P);
      click(pagex(0), SCALEY);
      /* a press slides across the pages the pattern has (40 steps: three), never onto one past the end */
      void (^slide)(void) = ^{
         mouse(NSEventTypeLeftMouseDown, pagex(0), SCALEY, 0, 1);
         for (int k = 1; k < 4; ++k) mouse(NSEventTypeLeftMouseDragged, pagex(k), SCALEY, 0, 1);
         mouse(NSEventTypeLeftMouseUp, pagex(3), SCALEY, 0, 1);
         pump();
      };
      const uint64_t t5 = trigs();
      slide();
      click(padx(1), PADY);
      CHECK(length() == 40 && trigs() == (t5 ^ 1ull << 33), "slide to page 3: %d", length());
      click(padx(1), PADY);
      /* a double-click ends the pattern with that page; a slide then stops at the new last page */
      dbl(pagex(1), SCALEY);
      CHECK(length() == 32, "double-click page 2: %d", length());
      slide();
      click(padx(1), PADY);
      CHECK(length() == 32 && trigs() == (t5 ^ 1ull << 17), "slide past the end: %d", length());
      click(padx(1), PADY);
      dbl(pagex(0), SCALEY);
      CHECK(length() == 16 && trigs() == t5, "double-click page 1: %d", length());
   }

   /* a value lights up under the mouse, and a double-click on it types a new one */
   {
      NSTextField *(^field)(void) = ^NSTextField *(void) {
         for (NSView *v in V.subviews) if ([v isKindOfClass:NSTextField.class]) return (NSTextField *)v;
         return nil;
      };
      void (^move)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) {
         [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(x, y) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
         pump();
      };
      /* types into the open field as a user would: the field editor's own text input and commands */
      void (^type)(const char *, SEL) = ^(const char *text, SEL how) {
         NSTextField *f = field();
         CHECK(f && [f.currentEditor isKindOfClass:NSTextView.class], "no field to type '%s' into", text);
         NSTextView *ed = (NSTextView *)f.currentEditor;
         [ed selectAll:nil];
         [ed insertText:[NSString stringWithUTF8String:text] replacementRange:ed.selectedRange];
         if (how) [ed doCommandBySelector:how];
         pump();
      };
      const SEL enter = @selector(insertNewline:), esc = @selector(cancelOperation:);
      CGFloat (^vy)(int) = ^CGFloat(int k) { return 52 + (k / 4) * 106 + 87; };   /* a knob's value line */
      const int pan = P_AMP + 6;
      char t[CLAP_NAME_SIZE];
      PA->value_to_text(P, pan, 64, t, sizeof t);
      CHECK(!strcmp(t, "0.0 (R 0.1 dB)"), "PAN at the centre reads %s", t);
      move(4, 300);
      const uint64_t plain = viewHash();
      move(kx(1, 6), ky(6));
      CHECK(viewHash() == plain, "the knob itself lit up");
      move(kx(1, 6) + 20, vy(6));
      const uint64_t lit = viewHash();
      CHECK(lit != plain, "PAN's value did not light up");
      shot(dir, "14_value_hover");
      move(4, 300);
      CHECK(viewHash() == plain, "the light stayed after the mouse left");

      /* Enter takes it; the field shows the value as it reads */
      dbl(kx(1, 6), vy(6));
      CHECK(field() && !strcmp(field().stringValue.UTF8String, "0.0"), "the field holds '%s'", field() ? field().stringValue.UTF8String : "(none)");
      CHECK(W.firstResponder == field().currentEditor, "the field has the keys");
      type("-12", NULL);
      shot(dir, "15_value_typing");
      type("-12", enter);
      CHECK(!field() && val(pan) == 52, "typed -12: %g", val(pan));
      dbl(kx(1, 6), ky(6));
      CHECK(val(pan) == 64, "a double-click on the knob no longer resets it: %g", val(pan));
      /* Esc drops it; text that reads as no value beeps and stays; a click elsewhere takes what reads */
      dbl(kx(1, 6), vy(6));
      type("30", esc);
      CHECK(!field() && val(pan) == 64, "Esc kept %g", val(pan));
      dbl(kx(1, 6), vy(6));
      type("abc", enter);
      CHECK(field() && val(pan) == 64, "unreadable text closed the field or moved PAN to %g", val(pan));
      click(1218, 300);
      CHECK(!field() && val(pan) == 64, "unreadable text left by a click: %g", val(pan));
      dbl(kx(1, 6), vy(6));
      type("+5", NULL);
      click(1218, 300);
      CHECK(!field() && val(pan) == 69, "a click elsewhere took %g", val(pan));
      dbl(kx(1, 6), vy(6));
      type("0", enter);
      CHECK(val(pan) == 64, "typed 0: %g", val(pan));

      /* the other forms: names (LFO lists, DEST by its PAGE), ratios, Hz, BEND's ranges, KIT ASSIGN's ADD */
      click(976 + 15, 30);   /* LFO1 */
      const double lfo[4] = {val(P_LFO), val(P_LFO + 1), val(P_LFO + 3), val(P_SYN)};
      /* TRIG and WAVE list every value, in the editor: the one shown ticked and where the value was; a pick is one change */
      begins = ends = 0;
      dbl(kx(4, 3), vy(3));
      CHECK(listOn() >= 0 && !field() && listBox().size.height == 11 * 18 && NSMinY(listBox()) + 18 * lfo[2] == vy(3) - 8 && listNow() == lfo[2] && listRow() == lfo[2],
            "WAVE's list: %d, %g lines from %g, at %d", listOn(), listBox().size.height / 18, NSMinY(listBox()), listNow());
      pickLine(10);
      flush();
      CHECK(listOn() == -1 && val(P_LFO + 3) == 10 && begins == 2 && ends == 2, "LFO1 WAVE picked RND: %g, %d gestures", val(P_LFO + 3), begins);   /* the first click's is empty */
      dbl(kx(4, 3), vy(3));
      CHECK(listNow() == 10 && NSMinY(listBox()) == 4, "WAVE's list at RND, kept in the window: from %g", NSMinY(listBox()));
      move(NSMidX(listBox()), NSMinY(listBox()) + 18 * 2 + 9);
      CHECK(listRow() == 2, "the line under the pointer: %d", listRow());
      shot(dir, "33_list");
      move(4, 300);
      CHECK(listRow() == -1 && listOn() >= 0, "the pointer away from it: %d", listRow());
      scroll(kx(4, 3), ky(3), -200, 0, 0, NO);
      CHECK(listOn() >= 0 && val(P_LFO + 3) == 10, "a scroll moved WAVE under the list: %g", val(P_LFO + 3));
      {   /* Esc closes it, and only it */
         NSEvent *const escape = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                                characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53];
         click(4, 300);
         right(padx(6), PADY);
         dbl(kx(4, 3), vy(3));
         CHECK(listOn() >= 0 && ![V performSelector:NSSelectorFromString(@"escape:") withObject:escape], "Esc passed the list by");
         pump();
         CHECK(listOn() == -1 && val(P_LFO + 3) == 10 && lockv(6, P_LFO + 3) == -1, "Esc: %d, WAVE %g", listOn(), val(P_LFO + 3));
         CHECK(![V performSelector:NSSelectorFromString(@"escape:") withObject:escape] && lockv(6, P_LFO + 3) == -1, "Esc after it");
         pump();
      }
      const uint64_t listTrigs = trigs();
      dbl(kx(4, 3), vy(3));
      click(padx(0), PADY);   /* a click elsewhere closes it, and does nothing more */
      CHECK(listOn() == -1 && trigs() == listTrigs && val(P_LFO + 3) == 10, "a click elsewhere: %d, trigs %llx", listOn(), (unsigned long long)trigs());
      dbl(kx(4, 3), vy(3));
      right(padx(0), PADY);   /* a right-click too */
      CHECK(listOn() == -1 && lockv(0, P_LFO + 3) == -1, "a right-click: %d", listOn());
      dbl(kx(4, 3), vy(3));   /* drawn, its line under the pointer lit; gone with a load or the window */
      const NSRect listWas = listBox();
      int lineLit[3], lineAfter[3];
      pixel(NSMinX(listWas) + 4, NSMinY(listWas) + 18 * listRow() + 9, lineLit);
      {
         Buf b = save();
         clap_istream_t is = {&b, r};
         CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is) && listOn() == -1, "a load left the list: %d", listOn());
      }
      pump();
      pixel(NSMinX(listWas) + 4, NSMinY(listWas) + 18 * 10 + 9, lineAfter);
      CHECK(lineLit[0] > 150 && lineAfter[0] < 100, "the list's lit line: %d, then %d", lineLit[0], lineAfter[0]);
      dbl(kx(4, 3), vy(3));
      CHECK(gui->hide(P) && listOn() == -1 && gui->show(P), "closing left the list: %d", listOn());
      dbl(kx(4, 2), vy(2));
      CHECK(listBox().size.height == 5 * 18, "TRIG's list: %g lines", listBox().size.height / 18);
      pickLine(2);
      CHECK(val(P_LFO + 2) == 2, "TRIG picked HOLD: %g", val(P_LFO + 2));
      /* Up and Down move the lit line, from the value shown and no further than the ends; Return or Enter picks it; other keys pass by */
      NSEvent *(^keyIn)(unsigned short, NSEventModifierFlags) = ^NSEvent *(unsigned short code, NSEventModifierFlags m) {
         NSEvent *k = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:W.windowNumber context:nil
                                     characters:@" " charactersIgnoringModifiers:@" " isARepeat:NO keyCode:code];
         NSEvent *back = [V performSelector:NSSelectorFromString(@"escape:") withObject:k];
         pump();
         return back;
      };
      dbl(kx(4, 2), vy(2));   /* TRIG at HOLD */
      CHECK(!keyIn(125, 0) && listRow() == 3 && !keyIn(125, 0) && listRow() == 4 && !keyIn(125, 0) && listRow() == 4, "Down: %d", listRow());
      CHECK(!keyIn(126, 0) && listRow() == 3 && val(P_LFO + 2) == 2 && listOn() >= 0, "Up: %d", listRow());
      CHECK(keyIn(125, NSEventModifierFlagCommand) && keyIn(14, 0) && listRow() == 3 && listOn() >= 0, "Cmd-Down or E moved it: %d", listRow());
      CHECK(!keyIn(36, 0) && listOn() == -1 && val(P_LFO + 2) == 3, "Return: %d, TRIG %g", listOn(), val(P_LFO + 2));
      CHECK(keyIn(125, 0) && keyIn(36, 0) && val(P_LFO + 2) == 3, "Down or Return with no list was taken");
      dbl(kx(4, 2), vy(2));
      move(4, 300);   /* the pointer away: nothing lit, and Down starts from the value */
      CHECK(listRow() == -1 && !keyIn(125, 0) && listRow() == 3, "from away: %d", listRow());
      for (int k = 0; k < 6; ++k) keyIn(126, 0);
      CHECK(listRow() == 0 && !keyIn(76, 0) && listOn() == -1 && val(P_LFO + 2) == 0, "Enter at the top: TRIG %g", val(P_LFO + 2));
      right(padx(7), PADY);   /* Return with nothing lit picks nothing: no lock, no change */
      dbl(kx(4, 2), vy(2));
      move(4, 300);
      flush();
      begins = ends = 0;
      const int returnSteps = undoSteps;
      CHECK(!keyIn(36, 0) && listOn() == -1 && val(P_LFO + 2) == 0 && lockv(7, P_LFO + 2) == -1 && !begins && undoSteps == returnSteps,
            "Return with nothing lit: %d, %g, lock %d, %d gestures, %d steps", listOn(), val(P_LFO + 2), lockv(7, P_LFO + 2), begins, undoSteps - returnSteps);
      right(padx(7), PADY);
      dbl(kx(4, 1), vy(1));   /* the other lists still type */
      CHECK(field() && listOn() == -1, "DEST opens a field");
      type("", esc);
      /* with a step held: that step's lock, one undo step, and the kit value stays */
      right(padx(3), PADY);
      const int listSteps0 = undoSteps;
      dbl(kx(4, 3), vy(3));
      pickLine(4);
      CHECK(lockv(3, P_LFO + 3) == 4 && val(P_LFO + 3) == 10 && undoSteps == listSteps0 + 1 && !strcmp(undoName, "Lock LFO1 WAVE") && !undoOpen,
            "WAVE picked on a held step: lock %d, kit %g, %d steps, %s", lockv(3, P_LFO + 3), val(P_LFO + 3), undoSteps - listSteps0, undoName);
      dbl(kx(4, 3), vy(3));
      CHECK(listNow() == 4 && undoSteps == listSteps0 + 1, "the held step's list at %d", listNow());
      click(4, 300);
      click(kx(4, 3), ky(3));
      right(padx(3), PADY);
      CHECK(lockv(3, P_LFO + 3) == -1, "unlocked");
      setp(P_LFO + 2, 0);
      dbl(kx(4, 0), vy(0));
      type("AMP", enter);
      dbl(kx(4, 1), vy(1));
      type("vol", enter);
      CHECK(val(P_LFO) == 2 && val(P_LFO + 1) == 5, "LFO1 PAGE AMP, DEST VOL: %g %g", val(P_LFO), val(P_LFO + 1));
      dbl(kx(0, 0), vy(0));   /* FM+ STAT's 1FRQ: one of its listed ratios */
      type("1/2", enter);
      PA->value_to_text(P, P_SYN, val(P_SYN), t, sizeof t);
      CHECK(!strcmp(t, "1/2"), "1FRQ typed 1/2: %s", t);
      const double mtune = val(P_MTUNE), bend = val(P_BEND);
      const CGFloat sx = 1224 + 128 - 12;   /* the right column's values, at each slider's top right */
      dbl(sx, 12 + 53 * 4 + 7);
      CHECK(field() && !strcmp(field().stringValue.UTF8String, "440.0 Hz"), "MAST TUN's field: %s", field() ? field().stringValue.UTF8String : "(none)");
      type("441.5", enter);
      CHECK(val(P_MTUNE) == 441.5, "MAST TUN typed 441.5: %g", val(P_MTUNE));
      dbl(sx, 12 + 53 * 3 + 7);
      type("1oct", enter);
      CHECK(val(P_BEND) == 3, "BEND typed 1oct: %g", val(P_BEND));
      const CGFloat bx = setupX(0), velY = SETUP_Y, wx = 1214 - 178 + 8 + 54 * 2 + 27, wy = 12 + 42 + 87;
      click(bx, velY);
      dbl(wx, wy);
      type("-20", enter);
      CHECK(val(P_ASSIGN + 2) == 44, "VEL 1 ADD typed -20: %g", val(P_ASSIGN + 2));
      dbl(wx, wy);
      type("0", enter);
      click(bx, velY);
      for (int i = 0; i < 4; ++i) setp(i < 2 ? P_LFO + i : i == 2 ? P_LFO + 3 : P_SYN, lfo[i]);
      setp(P_MTUNE, mtune);
      setp(P_BEND, bend);

      /* holding a step: the typed value is that step's lock; the kit value stays */
      right(padx(3), PADY);
      dbl(kx(1, 6), vy(6));
      type("+10", enter);
      CHECK(lockv(3, pan) == 74 && val(pan) == 64, "typed lock %d, kit %g", lockv(3, pan), val(pan));
      dbl(kx(1, 6), vy(6));
      type("+40", NULL);
      type("+40", enter);
      CHECK(lockv(3, pan) == 104 && ghost(1, 6, 64) && !ghost(1, 6, 104), "a typed lock's dot: lock %d", lockv(3, pan));
      setp(pan, 20);
      CHECK(ghost(1, 6, 20), "the typed lock's dot does not follow the kit value");
      setp(pan, 64);
      click(kx(1, 6), ky(6));   /* the unit's unlock */
      right(padx(3), PADY);
      CHECK(lockv(3, pan) == -1, "unlocked");
      /* a knob's value line is not the knob (the user, 2026-12-04): a double-click types it, a click there toggles nothing
       * (0.17.2 to 0.20.0 locked it once no double-click could come), and Esc leaves the lock as it was */
      const double gap = NSEvent.doubleClickInterval + 0.01;
      right(padx(3), PADY);
      dbl(kx(1, 6), vy(6));
      type("+10", enter);
      int steps0 = undoSteps;
      dbl(kx(1, 6), vy(6));
      CHECK(field() && !strcmp(field().stringValue.UTF8String, "+10.0"), "a lock's field holds '%s'", field() ? field().stringValue.UTF8String : "(none)");
      type("+20", esc);
      later(gap);
      pump();
      CHECK(lockv(3, pan) == 74 && undoSteps == steps0, "Esc on a lock's field: lock %d, %d undo steps", lockv(3, pan), undoSteps - steps0);
      click(kx(1, 6), vy(6));
      later(gap);
      pump();
      CHECK(lockv(3, pan) == 74 && undoSteps == steps0, "a click on a lock's value: lock %d, %d undo steps", lockv(3, pan), undoSteps - steps0);
      click(kx(1, 6), ky(6));   /* on the dial a click unlocks */
      CHECK(lockv(3, pan) == -1 && undoSteps == steps0 + 1 && !strcmp(undoName, "Unlock AMP PAN"), "the dial's click: lock %d, %s", lockv(3, pan), undoName);
      steps0 = undoSteps;
      dbl(kx(1, 6), vy(6));
      type("+20", esc);
      click(kx(1, 6), vy(6));
      later(gap);
      pump();
      CHECK(lockv(3, pan) == -1 && undoSteps == steps0, "a click on an unlocked value: lock %d, %d undo steps", lockv(3, pan), undoSteps - steps0);
      right(padx(3), PADY);
      /* with KEYBOARD CAPTURE on, the keys go to the field and come back after */
      click(1288, 12 + 53 * 6 + 29);
      CHECK(W.firstResponder == V, "capture on");
      const uint64_t trigs0 = trigs();
      /* a list with a key held: its step's lock, and the key stays held; other keys work as ever and move nothing in the list */
      key(NSEventTypeKeyDown, 22);
      dbl(kx(4, 3), vy(3));
      const int listAt = listRow();
      key(NSEventTypeKeyDown, 14);   /* E, a line's first letter */
      key(NSEventTypeKeyUp, 14);
      pump();
      CHECK(listOn() >= 0 && listRow() == listAt && trigs() == (trigs0 ^ 1ull << 10), "a key in the list: %d, line %d, trigs %llx", listOn(), listRow(), (unsigned long long)trigs());
      tap(14);
      pickLine(6);
      click(kx(4, 2), ky(2));   /* the key still holds step 6 */
      key(NSEventTypeKeyUp, 22);
      pump();
      CHECK(lockv(5, P_LFO + 3) == 6 && lockv(5, P_LFO + 2) >= 0 && trigs() == trigs0, "a list with a key held: WAVE %d, TRIG %d", lockv(5, P_LFO + 3), lockv(5, P_LFO + 2));
      right(padx(5), PADY);
      click(kx(4, 3), ky(3));
      click(kx(4, 2), ky(2));
      right(padx(5), PADY);
      CHECK(lockv(5, P_LFO + 3) == -1 && lockv(5, P_LFO + 2) == -1, "unlocked");
      /* a list opened with keys holding trigs goes when all of them are let go; one opened with none held stays */
      key(NSEventTypeKeyDown, 22);
      key(NSEventTypeKeyDown, 26);   /* pad 7 */
      dbl(kx(4, 3), vy(3));
      key(NSEventTypeKeyUp, 22);
      pump();
      CHECK(listOn() >= 0, "one key of two let go closed the list");
      key(NSEventTypeKeyUp, 26);
      pump();
      CHECK(listOn() == -1 && lockv(5, P_LFO + 3) == -1 && lockv(6, P_LFO + 3) == -1 && trigs() == trigs0, "all keys let go: list %d, WAVE %d %d, trigs %llx, were %llx", listOn(), lockv(5, P_LFO + 3), lockv(6, P_LFO + 3), (unsigned long long)trigs(), (unsigned long long)trigs0);
      dbl(kx(4, 3), vy(3));
      tap(22);
      CHECK(listOn() >= 0 && trigs() == (trigs0 ^ 1ull << 5), "a tap closed a list opened with no trig held: %d", listOn());
      tap(22);
      click(4, 300);
      CHECK(listOn() == -1 && trigs() == trigs0, "closed");
      dbl(kx(1, 6), vy(6));
      CHECK(W.firstResponder == field().currentEditor, "the field has the keys under capture");
      type("1", enter);   /* the key that is pad 1 */
      CHECK(val(pan) == 65 && W.firstResponder == V && !(trigs() & 1), "typed 1 under capture: %g", val(pan));
      setp(pan, 64);
      click(1288, 12 + 53 * 6 + 29);
      CHECK(W.firstResponder != V, "capture off");
   }

   /* a host resize scales the layout */
   uint32_t aw = 1000, ah = 100;
   CHECK(gui->can_resize(P) && gui->adjust_size(P, &aw, &ah), "adjust");
   CHECK(aw >= 684 && abs((int)ah - (int)(aw * MT_GUI_H / MT_GUI_W)) <= 1, "aspect %u %u", aw, ah);
   CHECK(gui->set_size(P, aw, ah), "set_size");
   CHECK(fabs(V.bounds.size.width - MT_GUI_W) < 1e-6 && fabs(V.bounds.size.height - MT_GUI_H) < 1e-6, "bounds %.17g x %.17g", V.bounds.size.width, V.bounds.size.height);

   for (uint32_t i = 0; i < 4 * 2300; ++i) {   /* where no window is dragged: as wide or as high as asked and no larger, and the same when asked about it */
      const uint32_t iw = i & 1 ? 600 + i / 4 : 5000, ih = i & 1 ? (i & 2 ? 5000 : (600 + i / 4) * 3 / 11) : (600 + i / 4) * 2 / 7;
      uint32_t w1 = iw, h1 = ih, w2, h2;
      gui->adjust_size(P, &w1, &h1);
      CHECK(h1 == w1 * MT_GUI_H / MT_GUI_W && w1 >= 684 && w1 <= 2736, "%ux%u: %ux%u", iw, ih, w1, h1);
      CHECK((w1 <= iw && h1 <= ih) || w1 == 684, "%ux%u does not fit into %ux%u", w1, h1, iw, ih);
      CHECK(w1 == iw || h1 == ih || w1 == 2736 || w1 == 684, "%ux%u could be larger in %ux%u", w1, h1, iw, ih);
      w2 = w1; h2 = h1;
      gui->adjust_size(P, &w2, &h2);
      CHECK(w1 == w2 && h1 == h2, "adjusting %ux%u again: %ux%u", w1, h1, w2, h2);
   }

   /* a resize is saved, and the host is told once it has paused */
   const int steps0 = undoSteps;
   CHECK(!dirties, "dirty before any resize (%d)", dirties);
   CHECK(gui->set_size(P, 1500, 425) && gui->set_size(P, 1710, 540), "set_size");
   pump();
   CHECK(!dirties, "dirty in the middle of a resize");
   later(0.55);
   pump(); pump();
   CHECK(dirties == 1 && width() == 1710, "dirty %d, width %d", dirties, width());
   CHECK(gui->set_size(P, 1710, 540), "the same size again");
   later(0.55);
   pump();
   CHECK(dirties == 1 && undoSteps == steps0, "an unchanged size is an edit");
   /* closing does not lose a resize that has not paused yet; hosts get the size the editor can have */
   CHECK(gui->set_size(P, 1600, 454) && gui->hide(P) && dirties == 2, "hide in a resize: dirty %d", dirties);
   CHECK(gui->show(P) && gui->set_size(P, 1710, 540) && gui->hide(P) && gui->show(P) && dirties == 3, "back");

   /* the size sign and its menu: "open" runs while the menu is */
   const CGFloat sizeX = 200, sizeY = 7;
   char settings[1200], line[64] = "";
   snprintf(settings, sizeof settings, "%s/Library/Application Support/Mono Extra.settings", home);
   const NSRect strip = NSMakeRect(176, 0, 72, 14);
   __block NSMenu *menu = nil;
   __block int menus = 0, cancels = 0;
   __block NSPoint menuAt = NSZeroPoint;
   __block void (^open)(void) = nil;
   Method mp = class_getInstanceMethod(NSMenu.class, @selector(popUpMenuPositioningItem:atLocation:inView:)), mc = class_getInstanceMethod(NSMenu.class, @selector(cancelTrackingWithoutAnimation));
   IMP was_mp = method_setImplementation(mp, imp_implementationWithBlock(^BOOL(NSMenu *m, NSMenuItem *it, NSPoint o, NSView *v) {
      CHECK(!it && (v == V || !V), "where the menu opens");
      menu = m; menuAt = o; ++menus;
      if (open) open();
      return YES;
   }));
   IMP was_mc = method_setImplementation(mc, imp_implementationWithBlock(^(NSMenu *m) { cancels += m == menu; }));
   /* the window is on no screen, then on the first */
   __block BOOL on = NO;
   Method ms = class_getInstanceMethod(NSWindow.class, @selector(screen));
   NSScreen *(*was_ms)(id, SEL) = (void *)method_getImplementation(ms);
   method_setImplementation(ms, imp_implementationWithBlock(^NSScreen *(NSWindow *w) { return w == W ? on ? NSScreen.screens[0] : nil : was_ms(w, @selector(screen)); }));
   [W setContentSize:NSMakeSize(1710, 540)];
   const NSRect parked = W.frame;
   void (^pick)(int) = ^(int k) {
      open = ^{ NSMenuItem *it = menu.itemArray[k]; CHECK(it.enabled, "%s is gray", it.title.UTF8String); [NSApp sendAction:it.action to:it.target from:it]; };
      click(sizeX, sizeY);
      open = nil;
   };
   void (^hover)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) { [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(x, y) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]]; };
   hover(600, 3);
   CHECK(!brightIn(strip), "the sign stands out");
   shot(dir, "17_size_sign");
   ndirty = 0;
   hover(sizeX, sizeY);
   CHECK(redrawn(sizeX, sizeY) && brightIn(strip) > 10, "the sign does not show that it can be pressed");
   ndirty = 0;
   hover(600, 3);
   CHECK(redrawn(sizeX, sizeY) && !brightIn(strip), "the sign stays lit");
   hover(sizeX, sizeY);
   open = ^{ CHECK(brightIn(strip), "the sign is faint while its menu is open"); };
   mouse(NSEventTypeLeftMouseDown, sizeX, sizeY, 0, 1);   /* the menu takes the mouseUp */
   open = nil;
   CHECK(!brightIn(strip), "the sign stays lit when its menu closes");
   CHECK(menus == 1 && menu.numberOfItems == 9 && !menu.autoenablesItems && menu.itemArray[5].isSeparatorItem, "%d menus, %ld lines", menus, (long)menu.numberOfItems);
   CHECK(fabs(menuAt.x - 176) < 1 && menuAt.y >= 14 && menuAt.y < 20, "the menu at %g, %g", menuAt.x, menuAt.y);
   static const int pct[5] = {50, 75, 100, 125, 150};
   for (int k = 0; k < 5; ++k) {
      NSMenuItem *it = menu.itemArray[k];
      char t[8];
      snprintf(t, sizeof t, "%d%%", pct[k]);
      CHECK(!strcmp(it.title.UTF8String, t) && it.state == (pct[k] == 125), "line %d: %s, state %ld", k, it.title.UTF8String, (long)it.state);
      CHECK(it.enabled, "%s is gray in a window on no screen", t);
   }
   CHECK(!strcmp(menu.itemArray[6].title.UTF8String, "Set 125% as Default Size") && menu.itemArray[6].enabled, "the last line: %s", menu.itemArray[6].title.UTF8String);
   /* right- and ctrl-click too; not in the middle of a drag, nor under a setup window */
   right(sizeX, sizeY);
   mouse(NSEventTypeLeftMouseDown, sizeX, sizeY, NSEventModifierFlagControl, 1);
   mouse(NSEventTypeLeftMouseUp, sizeX, sizeY, 0, 1);
   CHECK(menus == 3, "right- and ctrl-click: %d menus", menus);
   mouse(NSEventTypeLeftMouseDown, kx(0, 0), ky(0), 0, 1);
   right(sizeX, sizeY);
   mouse(NSEventTypeLeftMouseUp, kx(0, 0), ky(0), 0, 1);
   CHECK(menus == 3, "a menu in the middle of a drag");
   /* a size: the host refuses, accepts and leaves it to the editor, or does it itself */
   resizeMode = 0; resizes = 0;
   pick(1);
   CHECK(resizes == 1 && resizeW == 1026 && resizeH == 324 && width() == 1710, "refused: asked %ux%u, now %d", resizeW, resizeH, width());
   resizeMode = 1;
   pick(1);
   CHECK(resizes == 2 && width() == 1026 && V.frame.size.width == 1026 && V.frame.size.height == 324, "accepted: %d, %g", width(), V.frame.size.width);
   resizeMode = 2;
   pick(0);
   CHECK(resizes == 3 && resizeW == 684 && resizeH == 216 && width() == 684 && V.frame.size.width == 684, "50%%: %ux%u", resizeW, resizeH);
   shot(dir, "17_size_half");
   pick(4);
   CHECK(resizeW == 2052 && resizeH == 648 && width() == 2052, "150%%: %ux%u", resizeW, resizeH);
   pick(2);
   CHECK(resizeW == 1368 && resizeH == 432 && width() == 1368, "100%%: %ux%u", resizeW, resizeH);
   click(sizeX, sizeY);
   CHECK(menu.itemArray[2].state && !menu.itemArray[3].state && !menu.itemArray[6].enabled && !strcmp(menu.itemArray[6].title.UTF8String, "Set 100% as Default Size"), "at the default: %s", menu.itemArray[6].title.UTF8String);
   CHECK(NSMinX(W.frame) == NSMinX(parked) && NSMaxY(W.frame) == NSMaxY(parked), "a window on no screen was moved to %s", NSStringFromRect(W.frame).UTF8String);
   pick(3);
   CHECK(width() == 1710, "125%%: %d", width());
   later(0.55);
   pump();
   CHECK(dirties == 4, "the sizes picked mark the project once: %d", dirties);
   /* on a screen: what does not fit is gray, and a window that grows over the screen's edge is moved back onto it */
   {
      const NSRect v = NSScreen.screens[0].visibleFrame;
      on = YES;
      pick(0);
      const double chrome = W.frame.size.height - V.frame.size.height;
      /* A narrow display may correctly disable 100%. Exercise the same
       * growth and clamping with 50% and 75% on those screens. */
      const int large = v.size.width >= MT_GUI_W + 30 && v.size.height >= MT_GUI_H + chrome + 20 ? 2 : 1;
      static const double corner[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
      for (int c = 0; c < 4; ++c) {
         pick(large - 1);
         const double ox = round(NSMinX(v) + corner[c][0] * (v.size.width - W.frame.size.width)), oy = round(NSMinY(v) + corner[c][1] * (v.size.height - W.frame.size.height));
         [W setFrameOrigin:NSMakePoint(ox, oy)];
         const NSRect a = W.frame;
         pick(large);
         const NSRect b = W.frame;
         CHECK(NSMinX(b) >= NSMinX(v) && NSMaxX(b) <= NSMaxX(v) && NSMinY(b) >= NSMinY(v) && NSMaxY(b) <= NSMaxY(v), "corner %d: %s is not on the screen", c, NSStringFromRect(b).UTF8String);
         CHECK(NSMinX(b) == fmin(NSMinX(a), NSMaxX(v) - b.size.width) && (corner[c][1] ? NSMaxY(b) == NSMaxY(a) : NSMinY(b) == NSMinY(v)), "corner %d: moved more than it takes, to %s", c, NSStringFromRect(b).UTF8String);
      }
      const double x0 = NSMinX(v) + 30, y0 = NSMaxY(v) - W.frame.size.height - 20;   /* room enough: it stays */
      [W setFrameOrigin:NSMakePoint(x0, y0)];
      pick(large - 1);
      CHECK(NSMinX(W.frame) == x0 && NSMaxY(W.frame) == NSMaxY(v) - 20, "moved without need to %s", NSStringFromRect(W.frame).UTF8String);
      click(sizeX, sizeY);
      for (int k = 0; k < 5; ++k)
         CHECK(menu.itemArray[k].enabled == (MT_GUI_W * pct[k] / 100 <= v.size.width && MT_GUI_H * pct[k] / 100 + chrome <= v.size.height), "%d%% on a screen of %g", pct[k], v.size.width);
      /* a low screen grays by the height */
      Method mv = class_getInstanceMethod(NSScreen.class, @selector(visibleFrame));
      const NSRect low = NSMakeRect(NSMinX(v), NSMinY(v), 4000, MT_GUI_H * 5 / 4 + chrome - 1);
      IMP was_mv = method_setImplementation(mv, imp_implementationWithBlock(^NSRect(id sc) { (void)sc; return low; }));
      click(sizeX, sizeY);
      for (int k = 0; k < 5; ++k) CHECK(menu.itemArray[k].enabled == (k < 3), "%d%% on a low screen", pct[k]);
      method_setImplementation(mv, was_mv);
      /* a size refused moves nothing */
      [W setFrameOrigin:NSMakePoint(NSMaxX(v) - 500, NSMinY(v) - 100)];
      const NSRect over = W.frame;
      resizeMode = 0;
      pick(0);
      CHECK(NSEqualRects(W.frame, over) && NSMaxX(over) > NSMaxX(v), "a refused size moved the window to %s", NSStringFromRect(W.frame).UTF8String);
      resizeMode = 2;
      on = NO;
      [W setFrame:parked display:NO];
      pick(3);
      CHECK(width() == 1710, "125%% again: %d", width());
   }
   /* what is held is let go: a key's release never arrives while a menu is open */
   setp(64 + 5, 64);
   if (W.firstResponder != V) click(1288, 12 + 53 * 6 + 29);   /* KEYBOARD CAPTURE */
   key(NSEventTypeKeyDown, 18);
   CHECK([[V valueForKey:@"_heldKey"] intValue] == 1, "a key holds its trig");
   open = ^{ CHECK(![[V valueForKey:@"_heldKey"] intValue], "a trig is held while the menu is open"); };
   click(sizeX, sizeY);
   open = nil;
   key(NSEventTypeKeyUp, 18);
   click(1288, 12 + 53 * 6 + 29);
   /* closing the editor closes it */
   open = ^{ cancels = 0; gui->hide(P); CHECK(cancels == 1, "hiding leaves the menu open"); };
   click(sizeX, sizeY);
   open = nil;
   CHECK(gui->show(P), "show");
   cancels = 0;
   CHECK(gui->hide(P) && gui->show(P) && !cancels, "a menu that is closed was cancelled");
   later(0.55);
   pump();
   dirties = 3;

   /* Set 125% as Default Size: refused while there is nowhere to write it */
   pick(6);
   CHECK(access(settings, F_OK), "a settings file with no folder");
   snprintf(logs, sizeof logs, "mkdir -p '%s/Library/Application Support'", home);
   CHECK(!system(logs), "the folder");
   ndirty = 0;
   pick(6);
   CHECK(redrawn(sizeX, sizeY), "the sign does not say that it is the default");
   shot(dir, "18_size_default");
   FILE *sf = fopen(settings, "r");
   CHECK(sf && fgets(line, sizeof line, sf) && !strcmp(line, "editor_width 1710\n"), "settings: %s", line);
   fclose(sf);
   CHECK(dirties == 3, "the default size marked the project");
   method_setImplementation(ms, (IMP)was_ms);
   /* an instance that has no size opens at it; one that has keeps its own */
   {
      const clap_plugin_t *q = f->create_plugin(f, &host, P->desc->id);
      const clap_plugin_state_t *sq = q->get_extension(q, CLAP_EXT_STATE);
      const clap_plugin_state_context_t *cq = q->get_extension(q, CLAP_EXT_STATE_CONTEXT);
      uint32_t qw = 0, qh = 0;
      Buf b = {0};
      clap_ostream_t os = {&b, w};
      clap_istream_t is = {&b, r};
      CHECK(q->init(q) && sq->save(q, &os) && !b.d[WIDTH] && !b.d[WIDTH + 1], "a never opened instance has a size");
      CHECK(gui->create(q, CLAP_WINDOW_API_COCOA, false) && gui->get_size(q, &qw, &qh) && qw == 1710 && qh == 540, "a new instance opens at %u x %u", qw, qh);
      gui->destroy(q);
      /* once opened, no load moves it */
      CHECK(gui->set_size(P, 1368, 432), "100%%");
      b = save(); b.pos = 0;
      CHECK(sq->load(q, &is) && gui->create(q, CLAP_WINDOW_API_COCOA, false) && gui->get_size(q, &qw, &qh) && qw == 1710, "a load moved an opened editor: %u", qw);
      gui->destroy(q);
      q->destroy(q);
      /* a project's state brings its size; a preset's, or one saved before 0.8.4, does not */
      for (int k = 0; k < 4; ++k) {
         q = f->create_plugin(f, &host, P->desc->id);
         cq = q->get_extension(q, CLAP_EXT_STATE_CONTEXT);
         sq = q->get_extension(q, CLAP_EXT_STATE);
         b = save(); b.pos = 0;
         if (k == 3) {   /* as 0.5 to 0.8.3 saved it: the parameters before BANK and one empty pattern, no size */
            Buf v = {0};
            memcpy(v.d, b.d, PAT);
            v.d[7] = 5;
            v.d[PAT + 8] = 16;
            memset(v.d + LOCKS, 0xff, UI_STEPS * UI_LOCKS);
            v.n = WIDTH;
            b = v;
         }
         CHECK(q->init(q) && cq && (k == 0 ? cq->load(q, &is, CLAP_STATE_CONTEXT_FOR_PRESET) : k == 1 ? cq->load(q, &is, CLAP_STATE_CONTEXT_FOR_PROJECT) : sq->load(q, &is)), "load %d", k);
         CHECK(gui->create(q, CLAP_WINDOW_API_COCOA, false) && gui->get_size(q, &qw, &qh) && qw == (k == 0 || k == 3 ? 1710 : 1368), "load %d opens at %u", k, qw);
         gui->destroy(q);
         q->destroy(q);
      }
      /* a settings file that cannot be read as one */
      const char *const bad[3] = {"", "editor_width -4\n", "nonsense"};
      for (int k = 0; k < 4; ++k) {
         if (k < 3) { sf = fopen(settings, "w"); CHECK(sf && fputs(bad[k], sf) >= 0 && !fclose(sf), "write"); }
         else unlink(settings);
         q = f->create_plugin(f, &host, P->desc->id);
         CHECK(q->init(q) && gui->create(q, CLAP_WINDOW_API_COCOA, false) && gui->get_size(q, &qw, &qh) && qw == MT_GUI_W && qh == MT_GUI_H, "bad settings %d: %u", k, qw);
         gui->destroy(q);
         q->destroy(q);
      }
   }

   gui->destroy(P);
   CHECK(W.contentView.subviews.count == 0, "removed");
   V = nil;
   /* destroyed while the size menu is open: a fresh editor, so nothing of this test still holds it */
   __weak NSView *gone = nil;
   __unsafe_unretained NSView *view = nil;
   @autoreleasepool {
      CHECK(gui->create(P, CLAP_WINDOW_API_COCOA, false) && gui->set_parent(P, &cw) && gui->show(P), "a fresh editor");
      view = W.contentView.subviews.firstObject;
      gone = view;
   }
   @autoreleasepool {
      NSEvent *e = [NSEvent mouseEventWithType:NSEventTypeLeftMouseDown location:[view convertPoint:NSMakePoint(sizeX, sizeY) toView:nil] modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
      const int was = menus;
      open = ^{ cancels = 0; gui->destroy(P); CHECK(cancels && gone, "destroyed under its menu: cancelled %d times, %s", cancels, gone ? "alive" : "gone"); };
      [view mouseDown:e];
      CHECK(menus == was + 1, "no menu");
      open = nil;
   }
   method_setImplementation(mp, was_mp);
   method_setImplementation(mc, was_mc);
   CHECK(W.contentView.subviews.count == 0 && !gone, "removed, %s", gone ? "but alive" : "and gone");

   /* capture was off just now; a new editor of the same plug-in does not remember that */
   CHECK(gui->create(P, CLAP_WINDOW_API_COCOA, false) && gui->set_parent(P, &cw), "reopen");
   V = W.contentView.subviews.firstObject;
   CHECK(W.firstResponder == V, "a new editor remembered capture off, or waits for show to take the keys");
   CHECK(gui->show(P), "show");
   const uint64_t trigs0 = trigs();
   tap(18);
   CHECK((trigs() ^ trigs0) == 1, "a key in a new editor");
   {   /* a button's name presses nothing, now and for buttons to come: every name drawn as a title is clicked, and nothing changes */
      typedef struct { NSRect r; char t[32]; } Title;
      static Title titles[64];
      static int nt;
      Method m = class_getInstanceMethod(NSString.class, @selector(drawInRect:withAttributes:));
      void (*real)(id, SEL, NSRect, NSDictionary *) = (void *)method_getImplementation(m);
      IMP was = method_setImplementation(m, imp_implementationWithBlock(^(NSString *t, NSRect at, NSDictionary *a) {
         NSFont *font = a[NSFontAttributeName];
         const double weight = [[font.fontDescriptor objectForKey:NSFontTraitsAttribute][NSFontWeightTrait] doubleValue];
         if (nt < 64 && font.pointSize == 10 && fabs(weight - NSFontWeightMedium) < 0.01) {
            titles[nt].r = at;
            snprintf(titles[nt++].t, sizeof titles[0].t, "%s", t.UTF8String);
         }
         real(t, @selector(drawInRect:withAttributes:), at, a);
      }));
      BOOL (^same)(const Buf *, BOOL, int) = ^BOOL(const Buf *b, BOOL keys, int setup) {
         const Buf now = save();
         return now.n == b->n && !memcmp(now.d, b->d, now.n) && [[V valueForKey:@"_keys"] boolValue] == keys && [[V valueForKey:@"_setup"] intValue] == setup;
      };
      int probed = 0;
      for (int w = -1; w < 2; ++w) {   /* the editor, then each setup window */
         if (w >= 0) click(setupX(w), SETUP_Y);
         nt = 0;
         rectHash(NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H));
         const int n = nt;
         Title seen[64];
         memcpy(seen, titles, sizeof seen);
         const NSRect window = NSMakeRect(1214 - (w ? 254 : 178), 12, w ? 254 : 178, 254);
         for (int i = 0; i < n; ++i) {
            const NSRect at = seen[i].r;
            if (w >= 0 && !NSContainsRect(window, at)) continue;   /* a click outside a setup window closes it */
            const double tw = [[NSString stringWithUTF8String:seen[i].t] sizeWithAttributes:@{NSFontAttributeName: [NSFont monospacedSystemFontOfSize:10 weight:NSFontWeightMedium]}].width;
            const Buf before = save();
            const BOOL keys = [[V valueForKey:@"_keys"] boolValue];
            const int setup = [[V valueForKey:@"_setup"] intValue];
            for (int x = 0; x < 3; ++x) {   /* its start, middle and end */
               click(at.origin.x + 1 + (tw - 2) * x / 2, NSMidY(at) - 1);
               CHECK(same(&before, keys, setup), "a click on the name '%s' pressed something", seen[i].t);
            }
            ++probed;
         }
         if (w >= 0) click(setupX(w), SETUP_Y);
      }
      method_setImplementation(m, was);
      CHECK(probed >= 12, "only %d names", probed);
   }
   {   /* DEFAULT beside it: dim while capture is as this instance's editor opens; lit when not, and a click keeps that in the instance */
      const NSRect keep = NSMakeRect(1224 + 128 - 52, 12 + 53 * 6 + 17, 52, 24);
      const CGFloat kcx = 1224 + 38, y = NSMidY(keep);
      const uint64_t dim = rectHash(keep);
      CHECK(rectHash(NSMakeRect(1300, 331, 52, 10)) != rectHash(NSMakeRect(1300, 319, 52, 10)), "KEYBOARD CAPTURE's name is cut at its box");
      CHECK(rectHash(NSMakeRect(1296, 345, 2, 28)) == rectHash(NSMakeRect(1216, 345, 2, 28)), "the boxes of KEYBOARD CAPTURE and DEFAULT meet");
      oldStyle();   /* a single pattern's state, as these sizes are */
      const int steps0 = undoSteps;
      dirties = 0;
      click(NSMidX(keep), y);
      CHECK(save().n == STATE && !dirties && W.firstResponder == V, "DEFAULT kept what is kept: %d dirty", dirties);
      click(kcx, y);
      CHECK(W.firstResponder != V && rectHash(keep) != dim && !dirties, "capture off, and DEFAULT is not lit");
      click(NSMidX(keep), y);
      Buf kept = save();
      CHECK(kept.n == STATE + 1 && kept.d[7] == 8 && kept.d[STATE] == 1 && dirties == 1 && undoSteps == steps0 && rectHash(keep) == dim && W.firstResponder != V,
            "kept off: %d bytes, version %d, %d dirty, %d steps", (int)kept.n, kept.d[7], dirties, undoSteps - steps0);
      void (^reopen)(const clap_plugin_t *) = ^(const clap_plugin_t *x) {
         const clap_plugin_gui_t *xg = x->get_extension(x, CLAP_EXT_GUI);
         CHECK(xg->create(x, CLAP_WINDOW_API_COCOA, false) && xg->set_parent(x, &cw) && xg->show(x), "open");
         V = W.contentView.subviews.firstObject;
         pump();
      };
      gui->destroy(P);
      reopen(P);
      const uint64_t trigs1 = trigs();
      tap(18);
      CHECK(W.firstResponder != V && ![[V valueForKey:@"_keys"] boolValue] && trigs() == trigs1 && rectHash(keep) == dim, "reopened with capture on");
      /* another instance opens with it on; one loaded from this state, off */
      gui->destroy(P);
      const clap_plugin_t *q = f->create_plugin(f, &host, P->desc->id);
      CHECK(q && q->init(q), "another");
      reopen(q);
      CHECK(W.firstResponder == V, "another instance opened with capture off");
      ((const clap_plugin_gui_t *)q->get_extension(q, CLAP_EXT_GUI))->destroy(q);
      q->destroy(q);
      q = f->create_plugin(f, &host, P->desc->id);
      CHECK(q && q->init(q), "a third");
      clap_istream_t is = {&kept, r};
      kept.pos = 0;
      CHECK(((const clap_plugin_state_t *)q->get_extension(q, CLAP_EXT_STATE))->load(q, &is), "load the kept state");
      reopen(q);
      CHECK(W.firstResponder != V, "loaded with it off, it opened with capture on");
      ((const clap_plugin_gui_t *)q->get_extension(q, CLAP_EXT_GUI))->destroy(q);
      q->destroy(q);
      /* back on, and kept so: the state is version 6 again */
      reopen(P);
      click(kcx, y);
      CHECK(W.firstResponder == V && rectHash(keep) != dim, "capture on, and DEFAULT is not lit");
      shot(dir, "34_keep");
      click(NSMidX(keep), y);
      CHECK(save().n == STATE && save().d[7] == 6 && rectHash(keep) == dim, "kept on: %d bytes", (int)save().n);
      gui->destroy(P);
      reopen(P);
      CHECK(W.firstResponder == V, "reopened with capture off");
   }
   gui->destroy(P);
   [W close];
   P->destroy(P);
   CHECK(undoSteps > 0, "no undo steps");
   }

   if (part("edges")) {
   /* the window's edges and corners. Bitwig 6.1.10 lets AppKit resize the window, asks adjust_size, gives the window the
      answer, its top left corner staying, asks about that too, and sets each answer on its way back */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create");
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(180, 400, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskResizable backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "parent/show");
      V = W.contentView.subviews.firstObject;
      /* the title bar is SwiftUI, laid out again at every step: not here, where that is all the time there is (private: slower without) */
      Method layout = class_getInstanceMethod(NSWindow.class, NSSelectorFromString(@"_layoutViewTree"));
      if (layout) method_setImplementation(layout, imp_implementationWithBlock(^(id w) { (void)w; }));
      __block BOOL live = NO;
      __block NSUInteger buttons = 0, flags = 0;
      __block int moves = 0, asked = 0;
      __block NSPoint mouse = NSZeroPoint;
      class_addMethod(V.class, @selector(inLiveResize), imp_implementationWithBlock(^BOOL(id v) { (void)v; return live; }), "B@:");
      Method mb = class_getClassMethod(NSEvent.class, @selector(pressedMouseButtons)), mf = class_getClassMethod(NSEvent.class, @selector(modifierFlags));
      Method mo = class_getInstanceMethod(NSWindow.class, @selector(setFrameOrigin:)), ml = class_getClassMethod(NSEvent.class, @selector(mouseLocation));
      IMP was_ml = method_setImplementation(ml, imp_implementationWithBlock(^NSPoint(id c) { (void)c; return mouse; }));
      IMP was_mb = method_setImplementation(mb, imp_implementationWithBlock(^NSUInteger(id c) { (void)c; return buttons; }));
      IMP was_mf = method_setImplementation(mf, imp_implementationWithBlock(^NSUInteger(id c) { (void)c; return flags; }));
      void (*was_mo)(id, SEL, NSPoint) = (void *)method_getImplementation(mo);
      method_setImplementation(mo, imp_implementationWithBlock(^(id w, NSPoint o) { ++moves; was_mo(w, @selector(setFrameOrigin:), o); }));
      __block BOOL keepBottom = NO;   /* another host: the bottom left corner stays */
      __block void (^fit)(void);
      void (^const fit1)(void) = ^{
         const NSRect c = [W contentRectForFrameRect:W.frame];
         const uint32_t cw1 = (uint32_t)c.size.width, ch1 = (uint32_t)c.size.height;
         uint32_t aw1 = cw1, ah1 = ch1;
         ++asked;
         CHECK(g->can_resize(P) && g->adjust_size(P, &aw1, &ah1), "adjust");
         if (aw1 != cw1 || ah1 != ch1) {
            CHECK(asked < 9, "it goes on and on");
            NSRect r = [W frameRectForContentRect:NSMakeRect(0, 0, aw1, ah1)];
            r.origin = NSMakePoint(NSMinX(W.frame), keepBottom ? NSMinY(W.frame) : NSMaxY(W.frame) - r.size.height);
            [W setFrame:r display:NO];
            fit();
         }
         CHECK(g->set_size(P, aw1, ah1), "set_size");
      };
      fit = fit1;
      static const int edge[8][2] = {{1, 0}, {-1, 0}, {0, -1}, {0, 1}, {1, -1}, {-1, -1}, {1, 1}, {-1, 1}};
      int combo = 0;
      for (int seen = 1; seen >= 0; --seen)              /* the pointer is where the drag began, or has left already */
      for (int host2 = 0; host2 < 2; ++host2)
      for (int mod = 0; mod < 7; ++mod)                  /* none, then Option and Shift: for a while in the middle of the drag, from its start, and all along */
      if (mine(combo++))
      for (int e = 0; e < 8; ++e)
      for (int k = 0; k < 3 * 6; ++k) @autoreleasepool {
         static const uint32_t from[3] = {1368, 1000, 2300};
         const int ex = edge[e][0], ey = edge[e][1], way = k / 3, N = 40;
         const uint32_t fw = from[k % 3];
         keepBottom = host2;
         live = NO; buttons = 0; flags = 0;
         [W setFrame:[W frameRectForContentRect:NSMakeRect(180, 400, fw, fw * MT_GUI_H / MT_GUI_W)] display:NO];
         fit();
         NSRect s = W.frame;   /* where it starts, from where Option last changed */
         const NSRect s0 = s;
         const double chrome = s.size.height - V.frame.size.height;
         CHECK(V.frame.size.width == fw && NSMinX(s) == 180, "the start: %g at %g", V.frame.size.width, NSMinX(s));
         live = YES; buttons = 1; moves = 0;
         /* at the corner itself, or at its far ends (16 points along one edge); an edge is grabbed 17 points from its corners */
         const double at1 = k % 3 == 0 ? 0 : k % 3 == 1 ? 16 : -2, at2 = k % 3 == 2 ? 16 : 0;
         mouse = !seen ? NSMakePoint(NSMidX(s), NSMidY(s)) :
                 NSMakePoint(ex < 0 ? NSMinX(s) + at1 : ex > 0 ? NSMaxX(s) - at1 : k & 1 ? NSMinX(s) + 17 : NSMaxX(s) - 17,
                             ey < 0 ? NSMinY(s) + at2 : ey > 0 ? NSMaxY(s) - at2 : k & 1 ? NSMinY(s) + 17 : NSMaxY(s) - 17);
         const NSEventModifierFlags modf = !mod ? 0 : mod & 1 ? NSEventModifierFlagOption : NSEventModifierFlagShift;
         if (mod > 4) flags = modf;
         [V viewWillStartLiveResize];
         BOOL was = flags == NSEventModifierFlagOption, shifted = NO;
         for (int i = 1; i <= N; ++i) {
            const double t = (double)i / N, t2 = way == 2 ? sin(i * M_PI / N) : way == 3 ? sin(2 * i * M_PI / N) : t;
            const double out = round((way == 0 ? 300 : way == 1 ? -300 : way == 5 ? -2000 : 250) * (way == 4 ? 0 : t2));
            const double up = round((way == 0 ? 90 : way == 1 ? -90 : way == 5 ? -600 : way == 4 ? 70 : way == 3 ? -60 : 70) * (way == 2 || way == 3 ? sin(i * M_PI * 2 / N) : t));
            if (mod && mod < 5 && i == (mod > 2 ? 1 : N / 2)) flags = modf;
            if (mod && mod < 5 && i == (mod > 2 ? 11 : N / 2 + 10)) flags = 0;
            const BOOL mid = flags == NSEventModifierFlagOption, shift = flags == NSEventModifierFlagShift;
            shifted |= shift;
            if (mid != was) s = W.frame;
            was = mid;
            NSRect n = W.frame;   /* what is not dragged is where the window is; what is, by the pointer */
            double l = NSMinX(n), r = NSMaxX(n), b = NSMinY(n), u = NSMaxY(n);
            if (ex < 0) l = fmin(NSMinX(s0) - out, r - 100);
            if (ex > 0) r = fmax(NSMaxX(s0) + out, l + 100);
            if (ey < 0) b = fmin(NSMinY(s0) - up, u - 60);
            if (ey > 0) u = fmax(NSMaxY(s0) + up, b + 60);
            if (mid && ex) {   /* as AppKit (measured, macOS 27): the width by the edge's way, around the centre it had when Option went down */
               const double half = fmax(n.size.width + 2 * (ex < 0 ? NSMinX(n) - (NSMinX(s0) - out) : NSMaxX(s0) + out - NSMaxX(n)), 100) / 2;
               l = round(NSMidX(s) - half); r = l + 2 * half;
            }
            if (mid && ey) {
               const double half = fmax(n.size.height + 2 * (ey < 0 ? NSMinY(n) - (NSMinY(s0) - up) : NSMaxY(s0) + up - NSMaxY(n)), 60) / 2;
               b = round(NSMidY(s) - half); u = b + 2 * half;
            }
            if (shift) {   /* the shape is kept: an edge moves the two beside it, around the start's centre; a corner goes the shorter way */
               const double a = s0.size.width / s0.size.height;
               if (!ey) { const double hh = fmax(round((r - l) / a), 60); b = floor(NSMidY(s0) - hh / 2); u = b + hh; }
               else if (!ex) { const double ww = round((u - b) * a); l = floor(NSMidX(s0) - ww / 2); r = l + ww; }
               else {
                  const double ww = fmax(fmin(r - l, round((u - b) * a)), 300), hh = round(ww / a);
                  if (ex < 0) l = r - ww; else r = l + ww;
                  if (ey < 0) b = u - hh; else u = b + hh;
               }
            }
            const double pw1 = r - l, ph1 = u - b - chrome, w0 = n.size.width, h0 = n.size.height - chrome;
            asked = moves = 0;
            [W setFrame:NSMakeRect(l, b, r - l, u - b) display:NO];
            fit();
            n = W.frame;
            const double w = n.size.width, h = n.size.height - chrome;
            uint32_t gw1, gh1;
            CHECK(g->get_size(P, &gw1, &gh1) && gw1 == w && gh1 == h && V.frame.size.width == w && V.frame.size.height == h, "edge %d way %d: the window %gx%g, the plug-in %ux%u", e, way, w, h, gw1, gh1);
            CHECK(gh1 == gw1 * MT_GUI_H / MT_GUI_W && gw1 >= 684 && gw1 <= 2736, "edge %d way %d: %ux%u", e, way, gw1, gh1);
            CHECK(asked <= 2, "asked %d times", asked);
            CHECK(moves <= 1, "edge %d way %d mod %d: moved %d times", e, way, mod, moves);
            if (mid) {
               CHECK(fabs(NSMidX(n) - NSMidX(s)) <= 0.5 && fabs(NSMidY(n) - NSMidY(s)) <= 0.5, "edge %d way %d step %d: Option moved the centre by %g, %g", e, way, i, NSMidX(n) - NSMidX(s), NSMidY(n) - NSMidY(s));
            } else if (shifted && !seen) {
               CHECK(!moves, "edge %d way %d: moved with Shift, and the start not seen", e, way);
               continue;
            } else {
               CHECK(shifted || ex < 0 || ey > 0 || !moves, "edge %d way %d: %d moves%s", e, way, moves, host2 ? " of another host's window" : "");
               if ((host2 && !shifted) || (!seen && way == 4 && ex && ey)) continue;   /* pulled straight and the start not seen: an edge */
               if (!seen && mod && ex && ey) continue;
               CHECK(ex < 0 ? NSMaxX(n) == NSMaxX(s) : NSMinX(n) == NSMinX(s), "edge %d way %d mod %d step %d: sideways by %g", e, way, mod, i, ex < 0 ? NSMaxX(n) - NSMaxX(s) : NSMinX(n) - NSMinX(s));
               CHECK(ey > 0 ? NSMinY(n) == NSMinY(s) : NSMaxY(n) == NSMaxY(s), "edge %d way %d mod %d step %d: up by %g", e, way, mod, i, ey > 0 ? NSMinY(n) - NSMinY(s) : NSMaxY(n) - NSMaxY(s));
            }
            if (host2) continue;
            if (!ey && pw1 >= 684 && pw1 <= 2736) CHECK(w == pw1, "edge %d way %d mod %d: %g by a pointer at %g", e, way, mod, w, pw1);
            if (!ex && ph1 >= MT_GUI_H / 2 && ph1 <= MT_GUI_H * 2) CHECK(h == ph1, "edge %d way %d mod %d: %g high by a pointer at %g", e, way, mod, h, ph1);
            if (ex && ey && (seen || (!mod && i > 3 && pw1 != w0 && ph1 != h0))) {   /* a corner: nearest to the pointer on the diagonal */
               const double want = fmin(fmax((pw1 * MT_GUI_W + ph1 * MT_GUI_H) / (MT_GUI_W * (double)MT_GUI_W + MT_GUI_H * (double)MT_GUI_H) * MT_GUI_W, 684), 2736);
               CHECK(fabs(w - want) <= 1 || (pw1 == w && ph1 == h), "edge %d way %d step %d: %g, nearest is %g", e, way, i, w, want);
            }
         }
         /* a height stands for the three or four widths that have it */
         if (mod == 5 && !host2 && (way == 3 || way == 2) && (!ex || !ey))   /* around a centre an odd size is off by one */
            CHECK(fabs(W.frame.size.width - s0.size.width) <= (ey ? 5 : 1) && fabs(W.frame.size.height - s0.size.height) <= 1,
                  "edge %d way %d, Option: out and back is %gx%g, was %gx%g", e, way, W.frame.size.width, W.frame.size.height, s0.size.width, s0.size.height);
         if (!mod && !host2 && (way == 3 || (way == 2 && (!ex || !ey))))
            CHECK(ey ? fabs(W.frame.size.width - s.size.width) <= 3 && fabs(W.frame.size.height - s.size.height) <= (ex ? 1 : 0) : NSEqualRects(W.frame, s),
                  "edge %d way %d: out and back is %gx%g, was %gx%g", e, way, W.frame.size.width, W.frame.size.height, s.size.width, s.size.height);
      }
      /* a zoom is a live resize with no button down; a size set with the button down may be no live resize */
      for (int k = 0; k < 2; ++k) {
         live = !k; buttons = k; flags = 0;
         uint32_t zw = 1728, zh = 1060;
         moves = 0;
         [V viewWillStartLiveResize];
         [W setFrame:[W frameRectForContentRect:NSMakeRect(0, 0, 1728, 1060)] display:NO];
         CHECK(g->adjust_size(P, &zw, &zh) && zw == 1728 && zh == 1728 * MT_GUI_H / MT_GUI_W, "zoomed: %ux%u", zw, zh);
         CHECK(g->set_size(P, zw, zh) && !moves, "a zoomed window was moved");
      }
      live = NO;
      method_setImplementation(mb, was_mb);
      method_setImplementation(mf, was_mf);
      method_setImplementation(ml, was_ml);
      method_setImplementation(mo, (IMP)was_mo);
      fit = nil;
      g->destroy(P);
      [W close];
      P->destroy(P);
   }
   }

   if (part("super")) {
   /* SUPER: the editor is one track's. Its TRACK buttons bring another track's in its place, its machine's name opens the list
    * of machines; EDIT TRACK and MACHINE from the host do the same. */
   {
      enum { OWN = 6 * 256, EDIT = OWN + 31 };
      const CGFloat tx = 1224, ty = 277;   /* the TRACK row, where a single track has POLY */
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra");
      CHECK(P && P->init(P), "create SUPER");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "SUPER gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      uint32_t w0, h0, w1, h1;
      double v = -1;
      CHECK(g->set_parent(P, &pw) && g->show(P) && g->get_size(P, &w0, &h0), "SUPER parent/show");
      NSView *first = V = W.contentView.subviews.firstObject;
      CHECK(first && W.contentView.subviews.count == 1 && [[V valueForKey:@"_track"] intValue] == 0, "track 1's editor");
      shot(dir, "30_super_track1");
      /* TRACK's name presses nothing, nor does the lit button */
      callbacks = 0;
      click(tx + 20, ty + 7);
      click(tx + 10, ty + 29);
      CHECK(!callbacks, "a click on TRACK's name or on the track shown asked for something");
      click(tx + 21.6 * 2 + 10, ty + 29);   /* 3 */
      CHECK(callbacks && W.contentView.subviews.firstObject == first, "the button asks; the editor is not replaced under the click");
      P->on_main_thread(P);
      V = W.contentView.subviews.firstObject;
      CHECK(V && V != first && W.contentView.subviews.count == 1 && [[V valueForKey:@"_track"] intValue] == 2, "track 3's editor in its place");
      CHECK(PA->get_value(P, EDIT, &v) && v == 2, "EDIT TRACK follows: %g", v);
      shot(dir, "31_super_track3");
      /* the machine's name: a list of the twenty-two, the track's own ticked; a click elsewhere closes it */
      click(130, 27);
      CHECK(listOn() >= 0 && listNow() == 4 && listRow() == 4 && listBox().size.height == 22 * 18, "the machines' list: on %d, ticked %d", listOn(), listNow());
      shot(dir, "32_super_machines");
      click(600, 250);
      CHECK(listOn() < 0 && PA->get_value(P, OWN + 2 * 5, &v) && v == 4, "closed, the machine as it was");
      click(130, 27);
      NSView *before = V;
      begins = values = ends = flushes = callbacks = 0;
      pickLine(13);
      CHECK(listOn() < 0 && flushes == 1 && callbacks, "a pick: %d flush requests, %d callbacks", flushes, callbacks);
      flush();
      CHECK(begins == 1 && values == 1 && ends == 1, "the host is told as of a knob: %d begins, %d values, %d ends", begins, values, ends);
      flush();
      CHECK(begins == 1, "and once");
      P->on_main_thread(P);
      V = W.contentView.subviews.firstObject;
      CHECK(V && V != before && PA->get_value(P, OWN + 2 * 5, &v) && v == 13 && [[V valueForKey:@"_track"] intValue] == 2, "PHASER on track 3: machine %g", v);
      clap_param_info_t pi;
      for (uint32_t i = 0; i < PA->count(P); ++i) { CHECK(PA->get_info(P, i, &pi), "info"); if (pi.id == 2 * 256) break; }
      CHECK(!strcmp(pi.name, "3 CNTR"), "its first knob: %s", pi.name);
      shot(dir, "33_super_track3_phaser");
      click(130, 27);
      before = V;
      callbacks = 0;
      pickLine(13);
      CHECK(listOn() < 0 && !callbacks, "the machine it has: nothing is asked");
      {  /* the lanes over the pads as the track's slide and swing tracks; the pattern grid's CPY and PST take all six tracks */
         static uint8_t pat[MX_PATTERN_SIZE];
         __block int version = 0, number = 0;
         BOOL (^image)(void) = ^BOOL { NSData *d = [V valueForKey:@"patternSysex"]; return d && mx_open(d.bytes, (int)d.length, &version, &number, pat, MX_PATTERN_SIZE) == MX_PATTERN_SIZE; };
         V = W.contentView.subviews.firstObject;   /* track 3's */
         const MtUi *ui = ui_of();
         const uint64_t amp = atomic_load(&ui->pat[0].mask[UI_AMP]), lanes = rectHash(NSMakeRect(19, 281, 888, 42));
         superState = true;
         click(936 + 27, 325 + 9);       /* TRIGS: now SLD SWG */
         pump();
         CHECK(rectHash(NSMakeRect(19, 281, 888, 42)) != lanes, "the lanes are not drawn as the slide and swing tracks");
         CHECK(rectHash(NSMakeRect(19, 281 + 28, 420, 13)) == rectHash(NSMakeRect(19, 267, 420, 13)), "a third lane is drawn where there are two tracks");
         const uint64_t slideRow = rectHash(NSMakeRect(19, 281, 420, 13));
         undoSteps = 0;
         click(padx(2), 281 + 6);        /* the slide track, step 3 */
         pump();
         CHECK(rectHash(NSMakeRect(19, 281, 420, 13)) != slideRow, "the slide track's step is not drawn");
         click(padx(5), 281 + 14 + 6);   /* the swing track, step 6: off, it is one of every second */
         click(padx(2), 281 + 28 + 6);   /* no third track */
         click(463, 281 + 6);            /* a lane's name */
         CHECK(undoSteps == 2 && !strcmp(undoName, "Swing Track") && atomic_load(&ui->pat[0].mask[UI_AMP]) == amp, "two undo steps, no trig moved: %d, %s", undoSteps, undoName);
         CHECK(image() && pat[XP_SLIDE + 8 * 2 + 7] == 0x04 && pat[XP_SWING + 8 * 2 + 7] == (0xaa & ~0x20) && pat[XP_SWING + 8 * 3 + 7] == 0xaa && !pat[XP_SLIDE + 8 * 3 + 7],
               "track 3's slide and swing tracks in the pattern: %02x %02x", pat[XP_SLIDE + 8 * 2 + 7], pat[XP_SWING + 8 * 2 + 7]);
         click(936 + 27, 325 + 9);       /* the trigs again */
         click(padx(2), 281 + 6);
         CHECK(atomic_load(&ui->pat[0].mask[UI_AMP]) == (amp ^ 4) && !strcmp(undoName, "AMP Trig"), "AMP's lane again: %s", undoName);
         /* the grid: A01 copied, pasted into C05: every track's steps and the pattern's own, not the shown track's alone */
         CGFloat (^cx)(int) = ^CGFloat(int k) { return 1214 - 484 + 8 + 22 + k % 16 * 28 + 14; };
         CGFloat (^cy)(int) = ^CGFloat(int k) { return 12 + 38 + k / 16 * 22 + 11; };
         const CGFloat cpyX = 1214 - 484 + 32 + 15, pstX = cpyX + 34, bY = 12 + 254 - 30 + 9;
         {  /* a trig on track 1, which this editor does not show, put there by a dump */
            static uint8_t msg[MX_MESSAGE(MX_PATTERN_SIZE)], runs[2 * MX_PATTERN_SIZE];
            BOOL (*import)(id, SEL, NSData *) = (BOOL (*)(id, SEL, NSData *))objc_msgSend;
            CHECK(image(), "the pattern");
            pat[XP_AMP + 7] = 0x21;
            CHECK(import(V, sel_registerName("importSysexData:"), [NSData dataWithBytes:msg length:(NSUInteger)mx_dump(MX_PATTERN, MX_PATTERN_VERSION, 0, pat, MX_PATTERN_SIZE, msg, runs)]), "taken");
         }
         click(1288, PATTERN_Y);
         right(cx(0), cy(0));
         click(cpyX, bY);
         right(cx(36), cy(36));
         undoSteps = 0;
         click(pstX, bY);
         pump();
         CHECK(undoSteps == 1 && !strcmp(undoName, "Paste Pattern") && atomic_load(&ui->pat[36].mask[UI_AMP]) == (amp ^ 4), "pasted into C05: %d, %s", undoSteps, undoName);
         click(cx(36), cy(36));          /* C05 is played and shown: its dump is the one asked for */
         flush();
         P->on_main_thread(P);
         CHECK(image() && number == 36 && pat[XP_SLIDE + 8 * 2 + 7] == 0x04 && pat[XP_SWING + 8 * 2 + 7] == (0xaa & ~0x20) && pat[XP_AMP + 8 * 2 + 7] == (uint8_t)(amp ^ 4) && pat[XP_AMP + 7] == 0x21,
               "with the pattern's slide and swing tracks and track 1's trigs: pattern %d, %02x %02x %02x", number, pat[XP_SLIDE + 8 * 2 + 7], pat[XP_SWING + 8 * 2 + 7], pat[XP_AMP + 7]);
         click(cx(0), cy(0));
         flush();
         P->on_main_thread(P);
         click(1288, PATTERN_Y);         /* the grid closed */
         click(padx(2), 281 + 6);        /* and the AMP trig off again */
         superState = false;
         V = W.contentView.subviews.firstObject;
      }
      /* from the host: EDIT TRACK and MACHINE, at the size the window has */
      CHECK(g->set_size(P, w0 / 2, h0 / 2), "half the size");
      setp(EDIT, 4);
      P->on_main_thread(P);
      later(0.1);
      NSView *fifth = W.contentView.subviews.firstObject;
      CHECK(fifth && fifth != before && W.contentView.subviews.count == 1 && !fifth.hidden && [[fifth valueForKey:@"_track"] intValue] == 4, "track 5's editor in its place");
      CHECK(g->get_size(P, &w1, &h1) && w1 == w0 / 2 && h1 == h0 / 2 && fifth.frame.size.width == w1, "at the size the window has: %u x %u", w1, h1);
      setp(OWN + 4 * 5, 9);   /* track 5 takes REVERB: its editor again, under the new name */
      P->on_main_thread(P);
      later(0.1);
      NSView *reverb = W.contentView.subviews.firstObject;
      CHECK(reverb && reverb != fifth && W.contentView.subviews.count == 1, "the editor of track 5's new machine");
      setp(OWN + 5, 9);   /* another track's machine: the editor shown is replaced all the same, and nothing breaks */
      P->on_main_thread(P);
      CHECK(W.contentView.subviews.count == 1, "one editor still");
      {  /* the unit's memory through the editor (the size sign's menu): the kit being played as a SysEx file, changed and
            given back: it is played, and the editor is made anew a moment later, not under the call */
         NSView *old = V = W.contentView.subviews.firstObject;
         superState = true;
         undoSteps = 0;
         NSData *kit = [V valueForKey:@"kitSysex"];
         CHECK(undoSteps == 1, "the kit saved in the memory is an undo step: %d", undoSteps);
         static uint8_t image[MX_KIT_SIZE], msg[MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
         int version = 0, number = 0;
         CHECK(kit && mx_open(kit.bytes, (int)kit.length, &version, &number, image, MX_KIT_SIZE) == MX_KIT_SIZE && version == MX_KIT_VERSION,
               "the kit as a dump: %d bytes", (int)kit.length);
         CHECK(image[0x1c1] == 4 && image[0x1c1 + 1] == 13 && image[0x1c1 + 2] == 18 && image[0x1c1 + 4] == 13, "its machines, by the unit's numbers: %d %d %d %d", image[0x1c1], image[0x1c1 + 1], image[0x1c1 + 2], image[0x1c1 + 4]);
         image[0x0b + 4] = 33;
         image[0x1c1 + 2] = 5;
         NSData *file = [NSData dataWithBytes:msg length:(NSUInteger)mx_dump(MX_KIT, MX_KIT_VERSION, 5, image, MX_KIT_SIZE, msg, runs)];   /* at another place: one kit alone is played all the same */
         BOOL (*import)(id, SEL, NSData *) = (BOOL (*)(id, SEL, NSData *))objc_msgSend;
         callbacks = 0;
         CHECK(import(V, sel_registerName("importSysexData:"), file) && callbacks && undoSteps == 2, "a kit's file taken, an undo step: %d", undoSteps);
         CHECK(W.contentView.subviews.firstObject == old, "the editor is not replaced under the call");
         P->on_main_thread(P);
         later(0.1);
         V = W.contentView.subviews.firstObject;
         CHECK(V && V != old && W.contentView.subviews.count == 1, "the editor made anew for the kit");
         CHECK(PA->get_value(P, 4 * 256 + 56, &v) && v == 33, "the kit is played: track 5's level %g", v);
         CHECK(PA->get_value(P, OWN + 2 * 5, &v) && v == 3, "and track 3's machine %g", v);
         kit = [V valueForKey:@"kitSysex"];
         CHECK(kit && mx_open(kit.bytes, (int)kit.length, &version, &number, image, MX_KIT_SIZE) == MX_KIT_SIZE && number == 5 && image[0x0b + 4] == 33, "it is kit 6 that is played now: %d", number);

         CHECK(!import(V, sel_registerName("importSysexData:"), [@"not a dump" dataUsingEncoding:NSUTF8StringEncoding]), "a file of something else taken");
         msg[20] ^= 1;
         CHECK(!import(V, sel_registerName("importSysexData:"), [NSData dataWithBytes:msg length:file.length]), "a dump with a wrong checksum taken");
         CHECK(undoSteps == 3, "a file refused made an undo step");
         {  /* the pattern playing as a file, changed and given back */
            static uint8_t pat[MX_PATTERN_SIZE], pmsg[MX_MESSAGE(MX_PATTERN_SIZE)], pruns[2 * MX_PATTERN_SIZE];
            NSData *d = [V valueForKey:@"patternSysex"];
            CHECK(d && mx_open(d.bytes, (int)d.length, &version, &number, pat, MX_PATTERN_SIZE) == MX_PATTERN_SIZE && version == MX_PATTERN_VERSION && number == 0 && pat[XP_LENGTH] == 16,
                  "the pattern as a dump: %d bytes", (int)d.length);
            CHECK(pat[XP_KIT] == 0, "the pattern names the kit it was given with: %d", pat[XP_KIT]);
            pat[XP_KIT] = 5;                  /* the kit being played: else the pattern, which is the one playing, would bring kit 1 back */
            pat[XP_LENGTH] = 24;
            pat[XP_AMP + 8 * 4 + 7] = 0x09;   /* track 5, the one shown: AMP trigs on steps 1 and 4 */
            NSData *f = [NSData dataWithBytes:pmsg length:(NSUInteger)mx_dump(MX_PATTERN, MX_PATTERN_VERSION, 0, pat, MX_PATTERN_SIZE, pmsg, pruns)];
            CHECK(import(V, sel_registerName("importSysexData:"), f) && undoSteps == 4, "a pattern's file taken, an undo step: %d", undoSteps);
            d = [V valueForKey:@"patternSysex"];
            CHECK(d && mx_open(d.bytes, (int)d.length, &version, &number, pat, MX_PATTERN_SIZE) == MX_PATTERN_SIZE && pat[XP_LENGTH] == 24 && pat[XP_AMP + 8 * 4 + 7] == 0x09, "and it is the pattern now");
            const MtUi *ui = ui_of();
            CHECK(PA->get_value(P, 4 * 256 + 56, &v) && v == 33, "its kit is the one played: nothing is loaded: %g", v);
            CHECK(atomic_load(&ui->pat[0].mask[UI_AMP]) == 9 && atomic_load(&ui->pat[0].length) == 24, "which the editor shows: the trigs %llx", (unsigned long long)atomic_load(&ui->pat[0].mask[UI_AMP]));
         }
         {  /* the kit memory by number, as the menu's Load Kit and Save Kit As ask for one */
            BOOL (*kit)(id, SEL, int) = (BOOL (*)(id, SEL, int))objc_msgSend;
            const int steps = undoSteps;
            CHECK(kit(V, sel_registerName("saveKitNumber:"), 21) && undoSteps == steps + 1, "the kit saved as kit 21");
            setp(4 * 256 + 56, 77);
            CHECK(!kit(V, sel_registerName("loadKitNumber:"), 99) && !kit(V, sel_registerName("loadKitNumber:"), 129) && PA->get_value(P, 4 * 256 + 56, &v) && v == 77, "a kit never put there, or of no such number, loaded");
            old = V;
            callbacks = 0;
            CHECK(kit(V, sel_registerName("loadKitNumber:"), 21) && callbacks && undoSteps == steps + 2, "kit 21 loaded");
            P->on_main_thread(P);
            later(0.1);
            V = W.contentView.subviews.firstObject;
            CHECK(V && V != old && PA->get_value(P, 4 * 256 + 56, &v) && v == 33, "and played: track 5's level %g", v);
         }
         superState = false;
      }
      g->hide(P);
      setp(EDIT, 5);
      P->on_main_thread(P);
      CHECK(W.contentView.subviews.count == 1 && W.contentView.subviews.firstObject.hidden, "a hidden editor's successor is hidden");
      V = nil;
      g->destroy(P);
      CHECK(W.contentView.subviews.count == 0, "SUPER's editor removed");
      setp(EDIT, 0);
      P->on_main_thread(P);
      CHECK(W.contentView.subviews.count == 0, "no editor comes back by itself");
      [W close];
      P->destroy(P);
   }
   {  /* a single track has POLY there, no TRACK row, and its name is no button */
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.saw");
      CHECK(P && P->init(P), "create SAW");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "SAW's editor");
      V = W.contentView.subviews.firstObject;
      double v = -1;
      click(130, 27);
      CHECK(listOn() < 0 && [[V valueForKey:@"_track"] intValue] == -1, "a single track's name opened a list");
      click(1224 + 21.6 * 2 + 10, 277 + 29);
      flush();
      CHECK(PA->get_value(P, 61, &v) && v == 1, "POLY is where it was: %g", v);
      V = nil;
      g->destroy(P);
      [W close];
      P->destroy(P);
   }
   }

   if (part("effects")) {
   /* an FX machine's editor */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.phaser");
      CHECK(P && P->init(P), "create PHASER");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "PHASER gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "PHASER parent/show");
      V = W.contentView.subviews.firstObject;
      CHECK(V, "the PHASER editor view");
      shot(dir, "16_fx_phaser");
      NSTextField *(^field)(void) = ^NSTextField *(void) {
         for (NSView *sub in V.subviews) if ([sub isKindOfClass:NSTextField.class]) return (NSTextField *)sub;
         return nil;
      };
      CGFloat (^vy)(int) = ^CGFloat(int k) { return 52 + (k / 4) * 106 + 87; };
      dbl(kx(0, 6), vy(6));
      CHECK(!field(), "the unused knob opened a field");
      char t[CLAP_NAME_SIZE];
      CHECK(PA->value_to_text(P, P_SYN + 7, 64, t, sizeof t) && !strcmp(t, "0.0 (0.0 dB)"), "PHASER INP at 64 reads %s", t);
      dbl(kx(0, 7), vy(7));
      NSTextField *fd = field();
      CHECK(fd && !strcmp(fd.stringValue.UTF8String, "0.0"), "INP's field: %s", fd ? fd.stringValue.UTF8String : "none");
      NSTextView *ed = (NSTextView *)fd.currentEditor;
      [ed selectAll:nil];
      [ed insertText:@"-6" replacementRange:ed.selectedRange];
      [ed doCommandBySelector:@selector(insertNewline:)];
      pump();
      CHECK(val(P_SYN + 7) == 58 && !field(), "typed INP -6: %g", val(P_SYN + 7));
      g->destroy(P);
      [W close];
      P->destroy(P);
   }

   /* the FX machines' knobs in real units, and hiding those */
   {
      typedef struct { char t[64]; NSRect r; CGFloat w, size; } Text;
      static Text text[256];
      static int texts;
      Method m = class_getInstanceMethod(NSString.class, @selector(drawInRect:withAttributes:));
      void (*real)(id, SEL, NSRect, NSDictionary *) = (void *)method_getImplementation(m);
      IMP was = method_setImplementation(m, imp_implementationWithBlock(^(NSString *t, NSRect at, NSDictionary *a) {
         if (texts < 256) {
            snprintf(text[texts].t, sizeof text[0].t, "%s", t.UTF8String);
            text[texts].r = at;
            text[texts].w = [t sizeWithAttributes:a].width;
            text[texts++].size = ((NSFont *)a[NSFontAttributeName]).pointSize;
         }
         real(t, @selector(drawInRect:withAttributes:), at, a);
      }));
      void (^draw)(void) = ^{ pump(); texts = 0; rectHash(NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H)); };
      const Text *(^under)(CGFloat, CGFloat, CGFloat) = ^const Text *(CGFloat x, CGFloat y, CGFloat size) {
         for (int i = 0; i < texts; ++i)
            if (NSPointInRect(NSMakePoint(x, y), text[i].r) && text[i].size == size) return &text[i];
         return NULL;
      };
      int (^sized)(CGFloat) = ^int(CGFloat size) {   /* how many texts of this size are in the panels, each once: a view may draw twice */
         int n = 0;
         for (int i = 0; i < texts; ++i) {
            BOOL again = NO;
            for (int j = 0; j < i; ++j) again |= text[j].size == size && NSEqualRects(text[j].r, text[i].r);
            n += text[i].size == size && text[i].t[0] && text[i].r.origin.y < 266 && !again;
         }
         return n;
      };
      const char *(^number)(int) = ^const char *(int k) { const Text *t = under(kx(0, k), ky(k) + 37, 10); return t ? t->t : "(none)"; };
      const char *(^unit)(int) = ^const char *(int k) { const Text *t = under(kx(0, k), ky(k) + 49, 8.5); return t ? t->t : "(none)"; };
      NSTextField *(^field)(void) = ^NSTextField *(void) {
         for (NSView *v in V.subviews) if ([v isKindOfClass:NSTextField.class]) return (NSTextField *)v;
         return nil;
      };
      void (^type)(int, const char *, SEL) = ^(int k, const char *t, SEL how) {
         dbl(kx(0, k), ky(k) + 37);
         CHECK(field() && [field().currentEditor isKindOfClass:NSTextView.class], "no field to type '%s' into", t);
         flush();
         undoSteps = undoCancels = begins = ends = values = rescans = dirties = 0;
         NSTextView *ed = (NSTextView *)field().currentEditor;
         [ed selectAll:nil];
         [ed insertText:[NSString stringWithUTF8String:t] replacementRange:ed.selectedRange];
         [ed doCommandBySelector:how];
         pump();
      };
      const SEL enter = @selector(insertNewline:), esc = @selector(cancelOperation:);
      enum { MACHINES = 21, ENS = 11, DENS = 20 };
      static const char *const fx[MACHINES] = {"thru", "reverb", "chorus", "dynamix", "ringmod", "phaser", "flanger", "sin", "nois", "saw", "puls", "ens", "fmstat", "fmpar", "fmdyn", "vo6", "sid", "wave", "bbox", "ddrw", "dens"};
      static const int lines[MACHINES] = {1, 7, 8, 8, 4, 7, 7, 1, 3, 7, 7, 5, 6, 5, 6, 6, 4, 4, 4, 6, 3};   /* knobs of SYN with a second line; 8 of AMP, 6 of FILT, all of EFX and the LFO's SPD, INTL and DPTH have one */
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      const clap_plugin_gui_t *g;
      MtUi *ui;
      for (int f_ = 0; f_ < MACHINES; ++f_) {
         char id[64], name[32];
         snprintf(id, sizeof id, "works.reconstruction.monoextra.%s", fx[f_]);
         P = f->create_plugin(f, &host, id);
         CHECK(P && P->init(P), "create %s", fx[f_]);
         PA = P->get_extension(P, CLAP_EXT_PARAMS);
         g = P->get_extension(P, CLAP_EXT_GUI);
         CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "%s gui", fx[f_]);
         V = W.contentView.subviews.firstObject;
         draw();
         CHECK(sized(8.5) == lines[f_] + 26, "%s: %d second lines, with AMP's, FILT's, EFX's, SPD's, INTL's, DPTH's and TRK LV's", fx[f_], sized(8.5));
         snprintf(name, sizeof name, "29_units_%s", fx[f_]);
         shot(dir, name);
         for (int k = 0; k < 8; ++k) {
            char t[CLAP_NAME_SIZE], longest[CLAP_NAME_SIZE] = "";
            int at_[4] = {0, 127, 64, 0};
            size_t most = 0;
            for (int v = 0; v < 128; ++v) {   /* drawn at both ends, the centre and where it is longest */
               CHECK(PA->value_to_text(P, P_SYN + k, v, t, sizeof t), "text");
               const size_t n = [NSString stringWithUTF8String:t].length;
               if (n > most) { most = n; at_[3] = v; strcpy(longest, t); }
            }
            for (int j = 0; j < 4 && strchr(longest, '(') && !((f_ == ENS || f_ == DENS) && k < 3); ++j) {   /* PCH2-4's ratios are the unit's, and larger */
               setp(P_SYN + k, at_[j]);
               draw();
               char both[CLAP_NAME_SIZE];
               snprintf(both, sizeof both, "%s (%s)", number(k), unit(k));
               CHECK(PA->value_to_text(P, P_SYN + k, at_[j], t, sizeof t) && !strcmp(t, both), "%s knob %d at %d: drawn '%s', not '%s'", fx[f_], k, at_[j], both, t);
               const Text *a = under(kx(0, k), ky(k) + 49, 8.5);
               CHECK(a->w <= a->r.size.width && NSContainsRect(NSInsetRect(NSMakeRect(kx(0, k) - 27, ky(k) - 50, 54, 104), -3, -3), a->r), "%s: '%s' is %g wide", fx[f_], a->t, a->w);
            }
         }
         g->destroy(P);
         P->destroy(P);
      }
      /* DEP's line is of DEL, as DEL is written */
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.chorus");
      CHECK(P && P->init(P), "create CHORUS");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "CHORUS gui");
      V = W.contentView.subviews.firstObject;
      ui = *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_ui")));
      draw();
      CHECK(!strcmp(unit(0), "11.6 ms") && !strcmp(unit(1), "±5.62 ms") && !strcmp(unit(2), "0.50 Hz"), "CHORUS: %s, %s, %s", unit(0), unit(1), unit(2));
      ndirty = 0;
      setp(0, 127);
      pump();
      CHECK(redrawn(kx(0, 1), ky(1) + 49), "DEL leaves DEP's old line drawn");
      draw();
      CHECK(!strcmp(unit(0), "22.7 ms") && !strcmp(unit(1), "±11.2 ms"), "DEL 127: %s, %s", unit(0), unit(1));
      pump(); ndirty = 0; pump();
      CHECK(!redrawn(kx(0, 1), ky(1) + 49), "it redraws for nothing");
      setp(0, 64);
      flush();
      right(padx(2), PADY);
      drag(kx(0, 0), ky(0), 40);
      draw();
      const int locked = lockv(2, 0);
      char want[32];
      snprintf(want, sizeof want, "±%.2f ms", 0.5 * locked / 128.0 * 992 / 44.1);
      CHECK(locked >= 0 && locked != 64 && !strcmp(unit(1), want), "DEL locked at %d: %s, not %s", locked, unit(1), want);
      type(1, "1 ms", enter);   /* DEP, of the held step's DEL */
      const int dep = lockv(2, 1);
      CHECK(fabs(dep / 128.0 * locked / 128.0 * 992 / 44.1 - 1) < 0.1 && val(1) == 64 && lockv(3, 1) == -1 && undoSteps == 1, "DEP typed 1 ms: locked at %d of DEL %d", dep, locked);
      right(padx(2), PADY);
      right(padx(5), PADY);
      type(1, "1 ms", enter);   /* this step has no lock of DEL: the kit's */
      CHECK(lockv(5, 1) == (int)lrint(1 / (64 / 128.0 * 992 / 44.1) * 128), "DEP typed on a step without DEL: %d", lockv(5, 1));
      right(padx(5), PADY);
      type(1, "2 ms", enter);
      flush();
      CHECK(fabs(val(1) / 128 * 0.5 * 992 / 44.1 - 2) < 0.01 && values == 1 && !undoSteps, "DEP typed 2 ms: %g, %d values, %d steps", val(1), values, undoSteps);
      type(1, "20 ms", enter);
      CHECK(field(), "20 ms is further than DEP goes");
      [(NSTextView *)field().currentEditor doCommandBySelector:esc];
      pump();
      setp(1, 64);
      atomic_store(&ui->active[0], 32);
      draw();
      CHECK(!strcmp(unit(0), "5.99 ms") && !strcmp(unit(1), "±2.81 ms"), "a lock of DEL sounding: %s, %s", unit(0), unit(1));
      atomic_store(&ui->active[0], -1);
      atomic_store(&ui->mod[0], 32);
      draw();
      CHECK(!strcmp(unit(0), "17.2 ms") && !strcmp(unit(1), "±8.44 ms"), "DEL modulated: %s, %s", unit(0), unit(1));
      atomic_store(&ui->mod[0], 0);
      /* the field holds the number alone; a value with a unit, or a plain one */
      setp(2, 64);
      dbl(kx(0, 2), ky(2) + 49);
      CHECK(field() && !strcmp(field().stringValue.UTF8String, "64.0"), "the field holds '%s'", field() ? field().stringValue.UTF8String : "(none)");
      [(NSTextView *)field().currentEditor doCommandBySelector:esc];
      pump();
      type(2, "2 s", enter);
      CHECK(val(2) == 64, "SPD typed 2 s: %g", val(2));
      type(2, "10", enter);
      CHECK(val(2) == 10, "SPD typed 10: %g", val(2));
      type(2, "10 dB", enter);
      CHECK(field() && val(2) == 10, "SPD typed 10 dB: %g", val(2));
      [(NSTextView *)field().currentEditor doCommandBySelector:esc];
      pump();
      setp(2, 64);
      flush();

      /* AMP, FILT and EFX: every knob's line is the plug-in's, and fits; the longest at 90 BPM in 1/8 */
      {
         const char *(^top)(int, int) = ^const char *(int s, int k) { const Text *t = under(kx(s, k), ky(k) + 37, 10); return t ? t->t : "(none)"; };
         const char *(^low)(int, int) = ^const char *(int s, int k) { const Text *t = under(kx(s, k), ky(k) + 49, 8.5); return t ? t->t : "(none)"; };
         for (int pass = 0; pass < 2; ++pass) {
            atomic_store(&ui->bpm, pass ? 90 : 120);
            atomic_store(&ui->bar, pass ? 0.125f : 1);
            for (int k = 0; k < 24; ++k) {
               char t[CLAP_NAME_SIZE], both[CLAP_NAME_SIZE];
               int at_[4] = {0, 127, 64, 0};
               size_t most = 0;
               for (int v = 0; v < 128; ++v) {
                  CHECK(PA->value_to_text(P, P_AMP + k, v, t, sizeof t), "text");
                  const size_t n = [NSString stringWithUTF8String:t].length;
                  if (n > most) { most = n; at_[3] = v; }
               }
               const double was = val(P_AMP + k);
               for (int j = 0; j < 4; ++j) {
                  setp(P_AMP + k, at_[j]);
                  draw();
                  CHECK(PA->value_to_text(P, P_AMP + k, at_[j], t, sizeof t), "text");
                  const BOOL has = k != 10 && k != 11;   /* HPQ, LPQ */
                  snprintf(both, sizeof both, has ? "%s (%s)" : "%s", top(1 + k / 8, k % 8), low(1 + k / 8, k % 8));
                  CHECK(!strcmp(t, both), "knob %d at %d: drawn '%s', not '%s'", k, at_[j], both, t);
                  const Text *a = under(kx(1 + k / 8, k % 8), ky(k % 8) + 49, 8.5);
                  CHECK(!a == !has, "knob %d's second line", k);
                  if (a) CHECK(a->w <= a->r.size.width && NSContainsRect(NSInsetRect(NSMakeRect(kx(1 + k / 8, k % 8) - 27, ky(k % 8) - 50, 54, 104), -3, -3), a->r), "'%s' is %g wide", a->t, a->w);
               }
               setp(P_AMP + k, was);
            }
         }
         atomic_store(&ui->bpm, 120);
         atomic_store(&ui->bar, 1);
         /* WDTH's is from BASE as BASE is written: its lock, what sounds, its modulation */
         enum { BASE = P_FILT, WDTH };
         setp(WDTH, 32);
         draw();
         CHECK(!strcmp(low(2, 1), "+2.00 oct") && !strcmp(low(2, 0), "−2.00 oct"), "with the tracking: %s, %s", low(2, 0), low(2, 1));
         ndirty = 0;
         setp(BASE, 16);
         pump();
         CHECK(redrawn(kx(2, 1), ky(1) + 49), "BASE leaves WDTH's old line drawn");
         draw();
         CHECK(!strcmp(low(2, 1), "+4.00 oct"), "BASE 16: %s", low(2, 1));
         atomic_store(&ui->active[BASE], 24);
         draw();
         CHECK(!strcmp(low(2, 1), "+5.00 oct"), "BASE's lock sounding: %s", low(2, 1));
         atomic_store(&ui->active[BASE], -1);
         atomic_store(&ui->mod[BASE], -8);
         draw();
         CHECK(!strcmp(low(2, 1), "+3.00 oct"), "BASE modulated: %s", low(2, 1));
         atomic_store(&ui->mod[BASE], 0);
         right(padx(2), PADY);
         drag(kx(2, 0), ky(0), -20);
         const int base2 = lockv(2, BASE);
         draw();
         char want_[32];
         snprintf(want_, sizeof want_, (base2 + 32) / 8.0 - 2 < 9.995 ? "+%.2f oct" : "+%.1f oct", (base2 + 32) / 8.0 - 2);
         CHECK(base2 > 16 && !strcmp(low(2, 1), want_), "BASE locked at %d: WDTH %s, not %s", base2, low(2, 1), want_);
         dbl(kx(2, 1), ky(1) + 49);   /* and typed there it counts from that lock */
         NSTextView *ed = (NSTextView *)field().currentEditor;
         CHECK(field() && !strcmp(field().stringValue.UTF8String, "32.0"), "the field holds '%s'", field() ? field().stringValue.UTF8String : "(none)");
         [ed selectAll:nil];
         [ed insertText:@"x64" replacementRange:ed.selectedRange];
         [ed doCommandBySelector:enter];
         pump();
         CHECK(lockv(2, WDTH) == 64 - base2 && val(WDTH) == 32, "x64 over BASE %d: WDTH %d", base2, lockv(2, WDTH));
         right(padx(2), PADY);
         /* KEY SETUP's LPF: from the note to Hz at once */
         draw();
         ndirty = 0;
         setp(P_LPKEY, 0);
         pump();
         CHECK(redrawn(kx(2, 1), ky(1) + 49) && !redrawn(kx(2, 0), ky(0) + 49), "LPF leaves WDTH's old line drawn, or redraws BASE");
         draw();
         CHECK(!strcmp(low(2, 1), "117 Hz") && !strcmp(low(2, 0), "0 oct"), "LPF off: %s, BASE %s", low(2, 1), low(2, 0));
         setp(P_HPKEY, 0);
         draw();
         CHECK(!strcmp(low(2, 0), "7.28 Hz"), "HPF off: %s", low(2, 0));
         setp(P_LPKEY, 1); setp(P_HPKEY, 1); setp(BASE, 0); setp(WDTH, 127);
         /* DWID's is from DBAS likewise; a level typed for DSND stays on the side it is on */
         enum { DSND = P_EFX + 4, DBAS = P_EFX + 6, DWID };
         setp(DWID, 32);
         draw();
         CHECK(!strcmp(low(3, 7), "104 Hz") && !strcmp(low(3, 6), "15.5 Hz"), "DBAS 0: %s, %s", low(3, 6), low(3, 7));
         ndirty = 0;
         setp(DBAS, 32);
         pump();
         CHECK(redrawn(kx(3, 7), ky(7) + 49), "DBAS leaves DWID's old line drawn");
         draw();
         CHECK(!strcmp(low(3, 7), "695 Hz"), "DBAS 32: %s", low(3, 7));
         atomic_store(&ui->active[DBAS], 0);
         draw();
         CHECK(!strcmp(low(3, 7), "104 Hz"), "DBAS's lock sounding: %s", low(3, 7));
         atomic_store(&ui->active[DBAS], -1);
         atomic_store(&ui->mod[DBAS], 32);
         draw();
         CHECK(!strcmp(low(3, 7), "4.70 kHz"), "DBAS modulated: %s", low(3, 7));
         atomic_store(&ui->mod[DBAS], 0);
         setp(DBAS, 0); setp(DWID, 127); setp(DSND, 80);
         void (^into)(int, int, const char *) = ^(int sec, int k, const char *text_) {
            dbl(kx(sec, k), ky(k) + 37);
            CHECK(field(), "no field for '%s'", text_);
            NSTextView *e_ = (NSTextView *)field().currentEditor;
            [e_ selectAll:nil];
            [e_ insertText:[NSString stringWithUTF8String:text_] replacementRange:e_.selectedRange];
            [e_ doCommandBySelector:enter];
            pump();
         };
         into(3, 4, "-12 dB");
         CHECK(val(DSND) == 96, "DSND typed on the ping-pong side: %g", val(DSND));
         setp(DSND, 20);
         right(padx(4), PADY);
         into(3, 4, "-12 dB");
         CHECK(lockv(4, DSND) == 32 && val(DSND) == 20, "DSND typed on a held step, on its other side: %d", lockv(4, DSND));
         right(padx(4), PADY);
         flush();
         setp(DSND, 64);
         /* DPTH: on PTCH by DEST as it is written, and by WAVE; no line on another page */
         enum { PAGE = P_LFO, DEST, WAVE = P_LFO + 3, DPTH = P_LFO + 7 };
         const double destWas = val(DEST);
         setp(PAGE, 0); setp(DEST, 3); setp(DPTH, 127);
         draw();
         CHECK(!strcmp(top(4, 7), "127") && !strcmp(low(4, 7), "±3.07 st"), "DPTH: %s, %s", top(4, 7), low(4, 7));
         ndirty = 0;
         setp(DEST, 0);
         pump();
         CHECK(redrawn(kx(4, 7), ky(7) + 49), "DEST leaves DPTH's old line drawn");
         draw();
         CHECK(!strcmp(low(4, 7), "±26 ct"), "on 1/12: %s", low(4, 7));
         setp(WAVE, 7);
         draw();
         CHECK(!strcmp(low(4, 7), "−26 ct"), "IEXP: %s", low(4, 7));
         setp(WAVE, 0);
         atomic_store(&ui->active[DEST], 7);
         draw();
         CHECK(!strcmp(low(4, 7), "±49.1 st"), "DEST's lock sounding: %s", low(4, 7));
         atomic_store(&ui->active[DEST], -1);
         ndirty = 0;
         setp(PAGE, 2);
         pump();
         CHECK(redrawn(kx(4, 7), ky(7) + 49), "PAGE leaves DPTH's old line drawn");
         draw();
         CHECK(!strcmp(top(4, 7), "127") && !strcmp(low(4, 7), "(none)"), "on AMP: %s, %s", top(4, 7), low(4, 7));
         setp(PAGE, 0); setp(DEST, 3);
         into(4, 7, "1 st");
         CHECK(val(DPTH) == 41, "DPTH typed 1 st: %g", val(DPTH));
         setp(DEST, destWas); setp(DPTH, 0);
         /* ADD, in the SETUP windows: both rows' lines are inside, and inside what a redraw of the knob covers */
         const Text *(^above)(CGFloat, CGFloat, CGFloat) = ^const Text *(CGFloat x, CGFloat y, CGFloat size) {   /* in the window: drawn after its title */
            const Text *found = NULL;
            BOOL in = NO;
            for (int i = 0; i < texts; ++i) {
               in |= strstr(text[i].t, " SETUP") != NULL;
               if (in && text[i].size == size && NSPointInRect(NSMakePoint(x, y), text[i].r)) found = &text[i];
            }
            return found;
         };
         for (int win = 0; win < 2; ++win) {
            const NSRect frame = NSMakeRect(1214 - (win ? 254 : 178), 12, win ? 254 : 178, 254);
            click(setupX(win), SETUP_Y);
            for (int row = 0; row < 2; ++row) {
               const int id = P_ASSIGN + 6 * win + 3 * row;
               const double page0 = val(id), dest0 = val(id + 1), add0 = val(id + 2);
               const CGFloat ax = frame.origin.x + 8 + 54 * 2 + 27, ay = frame.origin.y + 42 + 104 * row + 50;
               char t[CLAP_NAME_SIZE];
               setp(id, 0); setp(id + 1, 4); setp(id + 2, 0);
               draw();
               const Text *n = above(ax, ay + 37, 10), *u = above(ax, ay + 49, 8.5);
               CHECK(n && u && PA->value_to_text(P, (clap_id)(id + 2), 0, t, sizeof t), "ADD's texts");
               char both[CLAP_NAME_SIZE];
               snprintf(both, sizeof both, "%s (%s)", n->t, u->t);
               CHECK(!strcmp(both, t) && !strcmp(u->t, "−24.6 st") && u->w <= u->r.size.width && NSContainsRect(frame, u->r)
                     && NSContainsRect(NSInsetRect(NSMakeRect(ax - 27, ay - 50, 54, 104), -3, -3), u->r), "ADD %d: '%s', not '%s'; %g wide, to %g", id, both, t, u->w, NSMaxY(u->r));
               ndirty = 0;
               setp(id + 1, 0);
               pump();
               CHECK(redrawn(ax, ay + 49), "DEST leaves ADD's old line drawn");
               setp(id, 2);
               draw();
               CHECK(above(ax, ay + 37, 10) && !above(ax, ay + 49, 8.5), "ADD on AMP has a line");
               setp(id, page0); setp(id + 1, dest0); setp(id + 2, add0);
               flush();
            }
            click(frame.origin.x + 4, NSMaxY(frame) - 3);   /* inside: it stays */
            draw();
            CHECK(above(frame.origin.x + 60, frame.origin.y + 15, 11), "the window ends before its knobs");
            char shotName[32];
            snprintf(shotName, sizeof shotName, "32_add_%s", win ? "key" : "vel");
            setp(P_ASSIGN + 6 * win + 3, 0); setp(P_ASSIGN + 6 * win + 5, 100);
            pump();
            shot(dir, shotName);
            setp(P_ASSIGN + 6 * win + 5, 64);
            click(setupX(win), SETUP_Y);
         }
         flush();
         /* TRK LV: the dB between its name and its number */
         const Text *(^dB)(void) = ^const Text *{ for (int i = 0; i < texts; ++i) if (text[i].size == 8.5 && text[i].r.origin.x > 1216 && text[i].r.origin.y < 40) return &text[i]; return NULL; };
         for (int v = 0; v <= 127; ++v) {
            setp(P_LEVEL, v);
            if (v % 16 > 1 && v != 127) continue;
            draw();
            char t[CLAP_NAME_SIZE], both[CLAP_NAME_SIZE];
            const Text *n = under(1340, 18, 10);
            CHECK(dB() && n && PA->value_to_text(P, P_LEVEL, v, t, sizeof t), "TRK LV's texts");
            snprintf(both, sizeof both, "%s (%s)", n->t, dB()->t);
            CHECK(!strcmp(both, t) && dB()->w <= dB()->r.size.width && NSMinX(dB()->r) >= 1224 + 37 && NSMaxX(dB()->r) <= 1352 - n->w, "TRK LV at %d: '%s', not '%s'; %g to %g, the number is %g wide", v, both, t, NSMinX(dB()->r), NSMaxX(dB()->r), n->w);
         }
         setp(P_LEVEL, 100);
         dbl(1340, 18);
         CHECK(field() && !strcmp(field().stringValue.UTF8String, "100.0"), "TRK LV's field: %s", field() ? field().stringValue.UTF8String : "(none)");
         ed = (NSTextView *)field().currentEditor;
         [ed selectAll:nil];
         [ed insertText:@"-12 dB" replacementRange:ed.selectedRange];
         [ed doCommandBySelector:enter];
         pump();
         CHECK(val(P_LEVEL) == 64, "TRK LV typed -12 dB: %g", val(P_LEVEL));
         setp(P_LEVEL, 100);
         flush();
      }

      /* Hide Precise Values: a line in the size sign's menu */
      __block NSMenu *menu = nil;
      __block BOOL hidesNow = NO;
      Method mp = class_getInstanceMethod(NSMenu.class, @selector(popUpMenuPositioningItem:atLocation:inView:));
      IMP was_mp = method_setImplementation(mp, imp_implementationWithBlock(^BOOL(NSMenu *n, NSMenuItem *it, NSPoint o, NSView *v) {
         menu = n;
         if (hidesNow) { NSMenuItem *h = n.itemArray.lastObject; [NSApp sendAction:h.action to:h.target from:h]; }
         return YES;
      }));
      void (^toggle)(void) = ^{ hidesNow = YES; click(200, 7); hidesNow = NO; };
      static char settings[1200], folder[1200], file[512];
      snprintf(settings, sizeof settings, "%s/Library/Application Support/Mono Extra.settings", home);
      snprintf(folder, sizeof folder, "mkdir -p '%s/Library/Application Support'", home);
      CHECK(!system(folder), "the folder");
      const char *(^read)(void) = ^const char *{
         FILE *sf = fopen(settings, "r");
         const size_t n = sf ? fread(file, 1, sizeof file - 1, sf) : 0;
         if (sf) fclose(sf);
         file[n] = 0;
         return file;
      };
      void (^write_)(const char *) = ^(const char *t) { FILE *sf = fopen(settings, "w"); CHECK(sf && fputs(t, sf) >= 0 && !fclose(sf), "write the settings"); };
      void (^wait)(void) = ^{ later(0.55); pump(); };
      write_("editor_width 1368\nhide_precisely 7\n\nno\xe9l and the rest\n");
      wait();
      const clap_plugin_t *other = f->create_plugin(f, &host, "works.reconstruction.monoextra.ens");   /* no editor open */
      CHECK(other && other->init(other), "create another");
      click(200, 7);
      CHECK(menu.numberOfItems == 9 && menu.itemArray[7].isSeparatorItem && !strcmp(menu.itemArray[8].title.UTF8String, "Hide Precise Values") && menu.itemArray[8].enabled && !menu.itemArray[8].state, "the line: %s", menu.itemArray.lastObject.title.UTF8String);
      draw();
      CHECK(sized(8.5) == 34 && sized(7.5) == 3, "before: %d second lines, %d cycles", sized(8.5), sized(7.5));
      const uint64_t shownHash = viewHash();
      CGFloat (^name)(void) = ^CGFloat { for (int i = 0; i < texts; ++i) if (!strcmp(text[i].t, "LFO1") && text[i].size == 12) return text[i].r.origin.y; return -1; };
      CHECK(name() == 18, "LFO1 over its cycle: %g", name());
      rescans = textRescans = undoSteps = dirties = values = 0;
      toggle();
      draw();
      CHECK(name() == 22, "LFO1 alone is in the middle of its tab: %g", name());
      CHECK(!sized(8.5) && !sized(7.5), "hidden: %d second lines, %d cycles", sized(8.5), sized(7.5));
      CHECK(!strcmp(number(0), "64.0") && !strcmp(number(1), "64.0") && !strcmp(number(7), "0.0"), "the numbers stay: %s %s %s", number(0), number(1), number(7));
      CHECK(textRescans == 2 && !rescans && !undoSteps && !dirties && !values, "two hosts read the texts again: %d, %d of values, %d steps", textRescans, rescans, undoSteps);
      CHECK(!strcmp(read(), "editor_width 1368\nhide_precisely 7\nno\xe9l and the rest\nhide_precise 1\n"), "the file: %s", file);
      char t[CLAP_NAME_SIZE];
      CHECK(PA->value_to_text(P, 2, 64, t, sizeof t) && !strcmp(t, "64.0"), "the host's text: %s", t);
      shot(dir, "30_hidden");
      click(200, 7);
      CHECK(menu.itemArray[8].state, "no tick");
      type(2, "1 Hz", enter);   /* typing a unit still works */
      CHECK(fabs(val(2) - 90.5) < 0.2, "typed 1 Hz: %g", val(2));
      setp(2, 64);
      {   /* the light hugs the one line */
         draw();
         int lit[3], low[3];
         [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(kx(0, 2), ky(2) + 37) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
         pump();
         pixel(kx(0, 2) - 12, ky(2) + 31, lit);
         pixel(kx(0, 2) - 12, ky(2) + 50, low);
         CHECK(lit[0] > 40 && low[0] < 40, "the light: %d %d", lit[0], low[0]);
         [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(600, 3) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
         pump();
      }
      /* the default size keeps it, and the other lines */
      CHECK(g->set_size(P, 1710, 540), "125%%");
      resizeMode = 1;
      click(200, 7);
      CHECK(!strncmp(menu.itemArray[6].title.UTF8String, "Set 125%", 8), "%s", menu.itemArray[6].title.UTF8String);
      [NSApp sendAction:menu.itemArray[6].action to:menu.itemArray[6].target from:menu.itemArray[6]];
      CHECK(!strcmp(read(), "editor_width 1710\nhide_precisely 7\nno\xe9l and the rest\nhide_precise 1\n"), "the file after a size: %s", file);
      CHECK(g->set_size(P, 1368, 432), "100%%");
      wait();
      /* back */
      textRescans = 0;
      toggle();
      draw();
      CHECK(sized(8.5) == 34 && sized(7.5) == 3 && textRescans == 2 && viewHash() == shownHash, "shown again: %d, %d, %d rescans", sized(8.5), sized(7.5), textRescans);
      CHECK(!strcmp(read(), "editor_width 1710\nhide_precisely 7\nno\xe9l and the rest\nhide_precise 0\n"), "the file: %s", file);
      /* another process changes the file: the open editor sees it within a moment, and the hosts hear */
      textRescans = 0;
      write_("hide_precise 1\n");
      wait();
      draw();
      CHECK(!sized(8.5) && textRescans == 2, "from elsewhere: %d second lines, %d rescans", sized(8.5), textRescans);
      wait();
      CHECK(textRescans == 2, "again for nothing: %d", textRescans);
      unlink(settings);
      wait();
      draw();
      CHECK(sized(8.5) == 34 && textRescans == 4, "the file gone: %d second lines, %d rescans", sized(8.5), textRescans);
      static const char *const no[] = {"", "hide_precise", "hide_precise 0", "hide_precise x\n", "hide_precisely 1\n", "  hide_precise 1\n", "#hide_precise 1\n", "hide_precise -1\n"};
      for (int i = 0; i < 8; ++i) {
         write_(no[i]);
         wait();
         draw();
         CHECK(sized(8.5) == 34, "'%s' hides", no[i]);
      }
      /* it cannot be saved: a line in the log, and nothing changes */
      write_("editor_width 1400\n");
      wait();
      chmod(settings, 0444);
      toggle();
      draw();
      CHECK(sized(8.5) == 34 && !strcmp(read(), "editor_width 1400\n"), "an unwritable file: %d second lines, %s", sized(8.5), file);
      chmod(settings, 0644);
      NSString *log = [NSString stringWithContentsOfFile:[NSString stringWithFormat:@"%s/Library/Logs/Mono Extra.log", home] encoding:NSUTF8StringEncoding error:nil];
      CHECK([log containsString:@"could not save the settings"], "the log says nothing");
      /* the unit's own texts in brackets stay */
      toggle();
      g->destroy(P);
      other->destroy(other);
      P->destroy(P);
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.ens");
      CHECK(P && P->init(P), "create ENS");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "ENS gui");
      V = W.contentView.subviews.firstObject;
      setp(1, 104);
      draw();
      const Text *ratio = under(kx(0, 1), ky(1) + 49, 10);
      CHECK(ratio && !strcmp(ratio->t, "(3/2)") && !sized(8.5), "ENS's interval: %s", ratio ? ratio->t : "(none)");
      shot(dir, "31_hidden_ens");
      unlink(settings);
      wait();
      g->destroy(P);
      P->destroy(P);
      [W close];
      method_setImplementation(mp, was_mp);
      method_setImplementation(m, was);
   }
   }

   if (part("cycles")) {
   /* an LFO's cycle as a note value, beside SPD's number and in the LFO's tab */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the cycles");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "cycle gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "cycle parent/show");
      V = W.contentView.subviews.firstObject;
      MtUi *ui = *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_ui")));
      flush();
      /* every text drawn, with where, how wide it comes out and its size */
      typedef struct { char t[64]; NSRect r; CGFloat w, size; } Text;
      static Text text[256];
      static int texts;
      Method m = class_getInstanceMethod(NSString.class, @selector(drawInRect:withAttributes:));
      void (*real)(id, SEL, NSRect, NSDictionary *) = (void *)method_getImplementation(m);
      method_setImplementation(m, imp_implementationWithBlock(^(NSString *t, NSRect at, NSDictionary *a) {
         if (texts < 256) {
            snprintf(text[texts].t, sizeof text[0].t, "%s", t.UTF8String);
            text[texts].r = at;
            text[texts].w = [t sizeWithAttributes:a].width;
            text[texts++].size = ((NSFont *)a[NSFontAttributeName]).pointSize;
         }
         real(t, @selector(drawInRect:withAttributes:), at, a);
      }));
      void (^draw)(void) = ^{ pump(); texts = 0; rectHash(NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H)); };
      const Text *(^under)(CGFloat, CGFloat, CGFloat) = ^const Text *(CGFloat x, CGFloat y, CGFloat size) {   /* the text of this size drawn over a point */
         for (int i = 0; i < texts; ++i)
            if (NSPointInRect(NSMakePoint(x, y), text[i].r) && text[i].size == size) return &text[i];
         return NULL;
      };
      const CGFloat sx = kx(4, 5), sy = 52 + 106;
      const char *(^number)(void) = ^const char *{ const Text *t = under(sx, sy + 87, 10); return t ? t->t : "(none)"; };
      const char *(^cycle)(void) = ^const char *{ const Text *t = under(sx, sy + 99, 8.5); return t ? t->t : "(none)"; };
      const char *(^tab)(int) = ^const char *(int l) { const Text *t = under(976 + 76 * l + 22, 16 + 21, 7.5); return t ? t->t : "(none)"; };
      enum { MULT = P_LFO + 4, SPD = P_LFO + 5 };
      void (^lfo)(int, int, int) = ^(int l, int spd, int mult) { setp(SPD + 8 * l, spd); setp(MULT + 8 * l, mult); draw(); };
      draw();
      CHECK(!strcmp(number(), "64") && !strcmp(cycle(), "2 bars"), "SPD reads '%s' over '%s'", number(), cycle());
      for (int l = 0; l < 3; ++l) CHECK(!strcmp(tab(l), "2 bars"), "LFO%d's tab: %s", l + 1, tab(l));
      shot(dir, "21_cycle");
      lfo(1, 107, 5);
      CHECK(!strcmp(tab(0), "2 bars") && !strcmp(tab(1), "13 Hz") && !strcmp(cycle(), "2 bars"), "LFO2's is its own: %s, %s, %s", tab(0), tab(1), cycle());
      lfo(1, 64, 0);
      /* every text fits where it is drawn, and within what a redraw of its control covers */
      static const struct { int spd, mult; float bpm, bar; const char *full, *brief; } shown[] = {
         {64, 3, 120, 1, "1/4", "1/4"}, {60, 3, 120, 1, "\u22481/4 +7%", "\u22481/4"}, {66, 3, 120, 1, "\u22481/4 \u22123%", "\u22481/4"},
         {85, 3, 120, 1, "\u22483/16", "\u22483/16"}, {96, 4, 120, 1, "1/8T", "1/8T"}, {107, 5, 90, 1, "\u22481/16T \u221210%", "\u22481/16T"},
         {3, 0, 120, 1, "\u224842.7 bars", "\u224843 bars"}, {1, 0, 120, 1, "128 bars", "128 bars"}, {100, 0, 120, 1, "1.28 bars", "\u22481.3 bars"},
         {13, 0, 120, 1, "\u22489.85 bars", "\u22489.8 bars"}, {64, 1, 120, 1, "1 bar", "1 bar"}, {64, 1, 120, 0.75, "\u22481.33 bars", "\u22481.3 bars"},
         {0, 3, 120, 1, "stopped", "stopped"}, {127, 6, 120, 1, "31.8 Hz", "32 Hz"}, {64, 5, 120, 1, "1/16", "1/16"}, {64, 5, 180, 1, "12.0 Hz", "12 Hz"}, {64, 5, 179, 1, "1/16", "1/16"}};
      for (unsigned i = 0; i < sizeof shown / sizeof shown[0]; ++i) {
         atomic_store(&ui->bpm, shown[i].bpm);
         atomic_store(&ui->bar, shown[i].bar);
         lfo(0, shown[i].spd, shown[i].mult);
         char n[8];
         snprintf(n, sizeof n, "%d", shown[i].spd);
         CHECK(!strcmp(number(), n) && !strcmp(cycle(), shown[i].full) && !strcmp(tab(0), shown[i].brief), "SPD %d MULT %d at %g, bar %g: '%s' over '%s', tab '%s'",
               shown[i].spd, shown[i].mult, shown[i].bpm, shown[i].bar, number(), cycle(), tab(0));
         const Text *a = under(sx, sy + 99, 8.5), *b = under(976 + 22, 16 + 21, 7.5);
         CHECK(a->w <= a->r.size.width && NSContainsRect(NSInsetRect(NSMakeRect(sx - 27, sy, 54, 104), -3, -3), a->r), "'%s' is %g wide", a->t, a->w);
         CHECK(b->w <= b->r.size.width && NSMaxX(b->r) <= 976 + 75 - 31 + 1, "'%s' is %g wide", b->t, b->w);
         if (i == 5) shot(dir, "22_cycle_longest");
      }
      atomic_store(&ui->bpm, 120);
      atomic_store(&ui->bar, 1);
      lfo(0, 64, 0);
      /* whatever it depends on redraws it */
      BOOL (^redraws)(void) = ^BOOL { pump(); const BOOL both = redrawn(sx, sy + 99) && redrawn(976 + 22, 37); ndirty = 0; return both; };
      pump(); ndirty = 0;
      setp(MULT, 3);
      CHECK(redraws(), "MULT leaves the old cycle drawn");
      setp(MULT, 6);
      redraws();
      atomic_store(&ui->bpm, 140);
      CHECK(redraws(), "the tempo leaves the old Hz drawn");
      setp(MULT, 0);
      redraws();
      atomic_store(&ui->bar, 0.75f);
      CHECK(redraws(), "the bar leaves the old count drawn");
      atomic_store(&ui->bpm, 120);
      atomic_store(&ui->bar, 1);
      pump(); ndirty = 0;
      CHECK(!redraws(), "it redraws for nothing");
      callbacks = 0;
      drag(kx(4, 4), ky(4), -110);
      CHECK(val(MULT) == 3 && callbacks > 0, "MULT turned here, and the host not told of SPD's text");
      setp(MULT, 0);
      /* a held step's locks, a lock sounding and the host's modulation read as what they make */
      right(padx(2), PADY);
      drag(kx(4, 4), ky(4), -110);
      draw();
      CHECK(lockv(2, MULT) == 3 && !strcmp(number(), "64") && !strcmp(cycle(), "1/4") && !strcmp(tab(0), "1/4"), "MULT locked at %d: '%s', tab '%s'", lockv(2, MULT), cycle(), tab(0));
      right(padx(2), PADY);
      draw();
      CHECK(!strcmp(cycle(), "2 bars") && !strcmp(tab(0), "2 bars"), "and let go: %s %s", cycle(), tab(0));
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      process(NULL, 2.0 / 4, true);
      process(NULL, 2.0 / 4 + 0.01, true);
      draw();
      CHECK(atomic_load(&ui->active[MULT]) == 3 && !strcmp(cycle(), "1/4") && !strcmp(tab(0), "1/4"), "the lock sounding: %d, %s, %s", atomic_load(&ui->active[MULT]), cycle(), tab(0));
      process(NULL, 0, false);
      P->stop_processing(P);
      P->deactivate(P);
      draw();
      CHECK(!strcmp(cycle(), "2 bars"), "stopped: %s", cycle());
      atomic_store(&ui->mod[SPD], -32);
      draw();
      CHECK(!strcmp(number(), "32") && !strcmp(cycle(), "4 bars") && !strcmp(tab(0), "4 bars"), "modulated: %s, %s, %s", number(), cycle(), tab(0));
      atomic_store(&ui->mod[SPD], 0);
      right(padx(2), PADY);
      CHECK(lockv(2, MULT) == 3, "step 3's MULT");
      click(kx(4, 4), ky(4));   /* unlocks it */
      right(padx(2), PADY);
      CHECK(lockv(2, MULT) == -1, "step 3's MULT unlocked");

      /* a cycle typed into SPD picks SPD and MULT, as one undo step */
      NSTextField *(^field)(void) = ^NSTextField *(void) {
         for (NSView *v in V.subviews) if ([v isKindOfClass:NSTextField.class]) return (NSTextField *)v;
         return nil;
      };
      void (^type)(const char *, SEL) = ^(const char *t, SEL how) {
         dbl(sx, sy + 87);
         CHECK(field() && [field().currentEditor isKindOfClass:NSTextView.class], "no field to type '%s' into", t);
         flush();
         undoSteps = undoCancels = values = rescans = dirties = 0;   /* not the clicks that opened it: with a step held the first one locks */
         NSTextView *ed = (NSTextView *)field().currentEditor;
         [ed selectAll:nil];
         [ed insertText:[NSString stringWithUTF8String:t] replacementRange:ed.selectedRange];
         if (how) [ed doCommandBySelector:how];
         pump();
      };
      const SEL enter = @selector(insertNewline:), esc = @selector(cancelOperation:);
      dbl(sx, sy + 99);
      CHECK(field() && !strcmp(field().stringValue.UTF8String, "64"), "the field holds '%s'", field() ? field().stringValue.UTF8String : "(none)");
      [(NSTextView *)field().currentEditor doCommandBySelector:esc];
      pump();
      static const struct { const char *typed; int spd, mult; } picks[] = {
         {"1/4", 64, 3}, {"1/8", 64, 4}, {"3/16", 85, 3}, {"1/8T", 96, 4}, {"1/12", 96, 4}, {"1/8.", 85, 3}, {"2 bars", 64, 0}, {"1 bar", 64, 1},
         {"1/1", 64, 1}, {"5 hz", 80, 4}, {"128 bars", 1, 0}, {"1/64", 127, 6}};
      for (unsigned i = 0; i < sizeof picks / sizeof picks[0]; ++i) {
         lfo(0, 10, 0);
         begins = ends = 0;
         const BOOL same = val(MULT) == picks[i].mult;
         type(picks[i].typed, enter);
         flush();
         CHECK(!field() && val(SPD) == picks[i].spd && val(MULT) == picks[i].mult, "typed %s: SPD %g, MULT %g", picks[i].typed, val(SPD), val(MULT));
         if (same) CHECK(!undoSteps && !rescans && begins == ends && values == 1, "%s moves only SPD, as a knob does: %d steps, %d values", picks[i].typed, undoSteps, values);
         else CHECK(undoSteps == 1 && rescans == 1 && begins == ends && !values && !undoOpen && !strcmp(undoName, "LFO1 MULT and SPD"), "%s: %d steps, %d rescans, %d values, %s", picks[i].typed, undoSteps, rescans, values, undoName);
         CHECK(!dirties, "mark_dirty beside the undo step");
      }
      /* of equal picks the MULT it has */
      lfo(0, 10, 5);
      type("1/4", enter);
      CHECK(val(SPD) == 16 && val(MULT) == 5, "1/4 at 32X: %g %g", val(SPD), val(MULT));
      setp(MULT, 2.6);   /* a host's value between two: it sounds as 8X */
      type("1/4", enter);
      flush();
      CHECK(val(SPD) == 64 && val(MULT) == 2.6 && !undoSteps && values == 1, "1/4 at a MULT of 2.6: %g %g, %d steps", val(SPD), val(MULT), undoSteps);
      setp(MULT, 5);
      setp(SPD, 16);
      /* a plain number is SPD's own; what reads as neither, or out of reach, stays open */
      type("32", enter);
      CHECK(val(SPD) == 32 && val(MULT) == 5, "typed 32: %g %g", val(SPD), val(MULT));
      static const char *const no[] = {"1/1024", "300 bars", "1/4x", "4 barz", "1/0", "fast"};
      for (int i = 0; i < 6; ++i) {
         type(no[i], enter);
         CHECK(field() && val(SPD) == 32 && val(MULT) == 5, "%s: %g %g", no[i], val(SPD), val(MULT));
         [(NSTextView *)field().currentEditor doCommandBySelector:esc];
         pump();
         CHECK(!field(), "Esc");
      }
      type("1/4", esc);
      CHECK(val(SPD) == 32 && val(MULT) == 5, "Esc took it: %g %g", val(SPD), val(MULT));
      /* LFO2's pair is its own */
      click(976 + 76 + 40, 32);
      type("1/16", enter);
      CHECK(val(SPD + 8) == 64 && val(MULT + 8) == 5 && val(SPD) == 32 && val(MULT) == 5 && !strcmp(undoName, "LFO2 MULT and SPD"), "LFO2: %g %g, %s", val(SPD + 8), val(MULT + 8), undoName);
      draw();
      CHECK(!strcmp(number(), "64") && !strcmp(cycle(), "1/16") && !strcmp(tab(1), "1/16") && !strcmp(tab(0), "1/8"), "LFO2's SPD: %s, %s, tabs %s %s", number(), cycle(), tab(1), tab(0));
      setp(SPD + 8, 64);
      setp(MULT + 8, 0);
      click(976 + 40, 32);
      lfo(0, 64, 0);
      /* held steps: their locks, MULT's only where it changes; the kit stays */
      right(padx(2), PADY);
      right(padx(5), PADY);
      type("1/4", enter);
      CHECK(lockv(2, SPD) == 64 && lockv(2, MULT) == 3 && lockv(5, SPD) == 64 && lockv(5, MULT) == 3 && lockv(3, SPD) == -1 && val(SPD) == 64 && val(MULT) == 0,
            "held: %d %d, kit %g %g", lockv(2, SPD), lockv(2, MULT), val(SPD), val(MULT));
      CHECK(undoSteps == 1 && !rescans && !strcmp(undoName, "Lock LFO1 SPD"), "the locks' step: %d, %s", undoSteps, undoName);
      type("1/8T", enter);
      CHECK(lockv(2, SPD) == 96 && lockv(2, MULT) == 4 && lockv(5, MULT) == 4, "held again: %d %d", lockv(2, SPD), lockv(2, MULT));
      type("128 bars", enter);
      CHECK(lockv(2, SPD) == 1 && lockv(2, MULT) == 0 && lockv(5, MULT) == 0, "the kit's MULT over a lock: %d %d", lockv(2, SPD), lockv(2, MULT));
      type("1/8T", enter);
      right(padx(5), PADY);
      type("12", enter);
      CHECK(lockv(2, SPD) == 12 && lockv(2, MULT) == 4 && lockv(5, SPD) == 96, "a plain number locks only SPD: %d %d", lockv(2, SPD), lockv(2, MULT));
      right(padx(2), PADY);
      right(padx(7), PADY);
      type("4 bars", enter);
      CHECK(lockv(7, SPD) == 32 && lockv(7, MULT) == -1 && val(SPD) == 64, "MULT as it is needs no lock: %d %d", lockv(7, SPD), lockv(7, MULT));
      /* the first held step's MULT is the one kept */
      right(padx(2), PADY);   /* 12 at 16X, with step 8's 32 at the kit's 1X */
      type("2 bars", enter);
      CHECK(lockv(2, SPD) == 4 && lockv(2, MULT) == 4 && lockv(7, SPD) == 4 && lockv(7, MULT) == 4, "step 3's MULT kept: %d %d, %d %d", lockv(2, SPD), lockv(2, MULT), lockv(7, SPD), lockv(7, MULT));
      right(padx(2), PADY);
      right(padx(7), PADY);
      /* the value's light covers both lines, as wide as the wider */
      setp(SPD, 1);
      draw();
      const NSRect lines = NSMakeRect(sx - 27, sy + 79, 54, 29);
      const uint64_t dark = rectHash(lines);
      [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(sx, sy + 100) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
      pump();
      CHECK(rectHash(lines) != dark, "the second line does not light up");
      shot(dir, "23_cycle_hover");
      {   /* the light stays within a redraw of the knob, and off the panel's edge, with the longest text too */
         atomic_store(&ui->bpm, 90);
         setp(SPD, 107);
         setp(MULT, 5);
         draw();
         int in[3], left[3], right_[3], below[3];
         pixel(sx - 28, sy + 81, in);
         pixel(sx - 31.5, sy + 92, left);
         pixel(sx + 31.5, sy + 92, right_);
         pixel(sx, sy + 106.5, below);
         CHECK(in[0] > 40 && left[0] < 40 && right_[0] < 40 && below[0] < 40, "the light's box: %d %d %d %d", in[0], left[0], right_[0], below[0]);
         setp(SPD, 85);
         setp(MULT, 3);
         draw();
         pixel(sx - 15, sy + 83, in);
         pixel(sx + 20, sy + 83, right_);
         CHECK(in[0] > 40 && right_[0] < 40, "the light hugs a short cycle: %d %d", in[0], right_[0]);
      }

      /* DTIM: the echo's distance, on a second line as SPD's */
      {
         enum { DTIM = P_EFX + 3 };
         const CGFloat dx = kx(3, 3), dy = 52;
         const char *(^top)(void) = ^const char *{ const Text *t = under(dx, dy + 87, 10); return t ? t->t : "(none)"; };
         const char *(^echo)(void) = ^const char *{ const Text *t = under(dx, dy + 99, 8.5); return t ? t->t : "(none)"; };
         atomic_store(&ui->bpm, 120);
         atomic_store(&ui->bar, 1);
         [V mouseExited:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(-5, 100) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
         lfo(0, 64, 0);
         CHECK(val(DTIM) == 64 && !strcmp(top(), "64.0") && !strcmp(echo(), "\u22481/4 +2%"), "DTIM %g reads '%s' over '%s'", val(DTIM), top(), echo());
         shot(dir, "26_echo");
         static const struct { double v; float bpm, bar; const char *number, *echo; } times[] = {
            {63, 120, 1, "63.0", "1/4"}, {20, 120, 1, "20.0", "\u22481/8T \u22122%"}, {127, 120, 1, "127.0", "1/2"}, {2, 120, 1, "2.0", "23.4 ms"}, {18, 60, 1, "18.0", "\u22481/8T \u221211%"}, {17, 60, 1, "17.0", "\u22481/16 +12%"},
            {13, 60, 1, "13.0", "\u22481/16 \u221212%"}, {6, 30, 1, "6.0", "\u22481/32 \u221212%"}, {8, 60, 1, "8.0", "\u22481/32 +12%"}, {0, 30, 1, "0.0", "1/256"}, {126, 120, 0.5, "126.0", "\u22480.99 bars"}, {126, 120, 0.125, "126.0", "\u22483.97 bars"},
            {63.46, 120, 1, "63.4", "1/4"}, {63.5, 120, 1, "63.5", "\u22481/4 +2%"}};
         for (unsigned i = 0; i < sizeof times / sizeof times[0]; ++i) {
            atomic_store(&ui->bpm, times[i].bpm);
            atomic_store(&ui->bar, times[i].bar);
            setp(DTIM, times[i].v);
            draw();
            CHECK(!strcmp(top(), times[i].number) && !strcmp(echo(), times[i].echo), "DTIM %g at %g, bar %g: '%s' over '%s'", times[i].v, times[i].bpm, times[i].bar, top(), echo());
            const Text *a = under(dx, dy + 99, 8.5);
            CHECK(a->w <= a->r.size.width && NSContainsRect(NSInsetRect(NSMakeRect(dx - 27, dy, 54, 104), -3, -3), a->r), "'%s' is %g wide", a->t, a->w);
            if (i == 4) shot(dir, "27_echo_longest");
         }
         /* every DTIM's line fits, at a tempo where none reads in ms and at one where many do */
         for (int bpm = 30; bpm <= 300; bpm += 270)
            for (int bar = 1; bar <= 8; bar *= 2)
               for (int k = 0; k < 128; ++k) {
                  atomic_store(&ui->bpm, bpm);
                  atomic_store(&ui->bar, bar / 4.0f);
                  setp(DTIM, k);
                  char t[CLAP_NAME_SIZE];
                  CHECK(PA->value_to_text(P, DTIM, k, t, sizeof t), "text");
                  t[strlen(t) - 1] = 0;
                  NSString *line = [NSString stringWithUTF8String:strchr(t, '(') + 1];
                  CHECK([line sizeWithAttributes:@{NSFontAttributeName: [NSFont monospacedSystemFontOfSize:8.5 weight:NSFontWeightRegular]}].width <= 60, "DTIM %d's '%s'", k, t);
               }
         atomic_store(&ui->bpm, 120);
         atomic_store(&ui->bar, 1);
         /* whatever it depends on redraws it */
         BOOL (^redrawsEcho)(void) = ^BOOL { pump(); const BOOL it = redrawn(dx, dy + 99); ndirty = 0; return it; };
         setp(DTIM, 127);
         redrawsEcho();
         CHECK(!redrawsEcho(), "the echo redraws for nothing");
         atomic_store(&ui->bar, 0.5f);
         CHECK(redrawsEcho(), "the bar leaves the old echo drawn");
         atomic_store(&ui->bpm, 140);
         CHECK(!redrawsEcho(), "bars do not depend on the tempo");
         setp(DTIM, 1);
         CHECK(redrawsEcho(), "a value");
         atomic_store(&ui->bpm, 120);
         CHECK(redrawsEcho(), "the tempo leaves the old ms drawn");
         atomic_store(&ui->bar, 1);
         /* a held step's lock, a lock sounding, a drag under it and the host's modulation */
         setp(DTIM, 64);
         flush();
         right(padx(2), PADY);
         drag(kx(3, 3), ky(3), 4);
         draw();
         const int locked = lockv(2, DTIM);
         CHECK(locked >= 0 && locked < 64, "DTIM locked at %d", locked);
         char want[CLAP_NAME_SIZE];
         CHECK(PA->value_to_text(P, DTIM, locked, want, sizeof want) && !strncmp(want, top(), strlen(top())) && strstr(want, echo()) && strcmp(echo(), "\u22481/4 +2%"), "held: '%s' over '%s', not '%s'", top(), echo(), want);
         right(padx(2), PADY);
         draw();
         CHECK(!strcmp(echo(), "\u22481/4 +2%"), "let go: %s", echo());
         atomic_store(&ui->active[DTIM], 31);
         draw();
         CHECK(!strcmp(top(), "31.0") && !strcmp(echo(), "1/8"), "a lock sounding: %s, %s", top(), echo());
         atomic_store(&ui->active[DTIM], -1);
         atomic_store(&ui->mod[DTIM], -1);
         draw();
         CHECK(!strcmp(top(), "63.0") && !strcmp(echo(), "1/4"), "modulated: %s, %s", top(), echo());
         atomic_store(&ui->mod[DTIM], 0);
         right(padx(2), PADY);
         click(kx(3, 3), ky(3));   /* unlocks it */
         right(padx(2), PADY);
         CHECK(lockv(2, DTIM) == -1, "step 3's DTIM unlocked");
         /* the field holds the number alone; a length typed picks the nearest DTIM, as a knob's move */
         void (^typeEcho)(const char *, SEL) = ^(const char *t, SEL how) {
            dbl(dx, dy + 87);
            CHECK(field() && [field().currentEditor isKindOfClass:NSTextView.class], "no field to type '%s' into", t);
            flush();
            undoSteps = undoCancels = begins = ends = values = rescans = dirties = 0;
            NSTextView *ed = (NSTextView *)field().currentEditor;
            [ed selectAll:nil];
            [ed insertText:[NSString stringWithUTF8String:t] replacementRange:ed.selectedRange];
            if (how) [ed doCommandBySelector:how];
            pump();
         };
         setp(DTIM, 63.5);
         dbl(dx, dy + 99);
         CHECK(field() && !strcmp(field().stringValue.UTF8String, "63.5"), "the field holds '%s'", field() ? field().stringValue.UTF8String : "(none)");
         [(NSTextView *)field().currentEditor doCommandBySelector:esc];
         pump();
         static const struct { const char *typed; double v; } lengths[] = {{"1/4", 63}, {"1/8T", 20}, {"1/8.", 47}, {"3/16", 47}, {"1/2", 127}, {"250 ms", 31}, {"0.25 bars", 63}, {"4 Hz", 31}, {"12", 12}, {"12.5", 12.5}, {"64.0 (1/8)", 64}};
         for (unsigned i = 0; i < sizeof lengths / sizeof lengths[0]; ++i) {
            setp(DTIM, 5);
            typeEcho(lengths[i].typed, enter);
            flush();
            CHECK(!field() && val(DTIM) == lengths[i].v, "typed %s: DTIM %g", lengths[i].typed, val(DTIM));
            CHECK(begins == 1 && ends == 1 && values == 1 && !undoSteps && !rescans && !dirties, "%s as a knob's move: %d values, %d steps", lengths[i].typed, values, undoSteps);
         }
         setp(DTIM, 5);
         static const char *const refused[] = {"1/1", "1 bar", "1/513", "1/4x", "4 barz", "2000 ms", "soon"};
         for (int i = 0; i < 7; ++i) {
            typeEcho(refused[i], enter);
            CHECK(field() && val(DTIM) == 5, "%s: %g", refused[i], val(DTIM));
            [(NSTextView *)field().currentEditor doCommandBySelector:esc];
            pump();
            CHECK(!field(), "Esc");
         }
         /* held steps: their locks */
         right(padx(2), PADY);
         right(padx(5), PADY);
         typeEcho("1/8T", enter);
         CHECK(lockv(2, DTIM) == 20 && lockv(5, DTIM) == 20 && lockv(3, DTIM) == -1 && val(DTIM) == 5 && undoSteps == 1 && !values, "locked: %d %d, kit %g", lockv(2, DTIM), lockv(5, DTIM), val(DTIM));
         draw();
         CHECK(!strcmp(top(), "20.0") && !strcmp(echo(), "\u22481/8T \u22122%"), "the lock's echo: %s", echo());
         right(padx(2), PADY);
         right(padx(5), PADY);
         /* the light covers both lines and stays within a redraw of the knob */
         atomic_store(&ui->bpm, 60);
         setp(DTIM, 18);
         draw();
         const NSRect both = NSMakeRect(dx - 27, dy + 79, 54, 26);
         const uint64_t unlit = rectHash(both);
         [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(dx, dy + 102) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
         pump();
         CHECK(rectHash(both) != unlit, "the echo's line does not light up");
         shot(dir, "28_echo_hover");
         int in[3], left[3], right_[3], below[3];
         pixel(dx - 27, dy + 81, in);
         pixel(dx - 31.5, dy + 92, left);
         pixel(dx + 31.5, dy + 92, right_);
         pixel(dx, dy + 106, below);
         CHECK(in[0] > 40 && left[0] < 40 && right_[0] < 40 && below[0] < 40, "the light's box: %d %d %d %d", in[0], left[0], right_[0], below[0]);
         setp(DTIM, 63);
         draw();
         pixel(dx - 15, dy + 83, in);
         pixel(dx + 20, dy + 83, right_);
         CHECK(in[0] > 40 && right_[0] < 40, "the light hugs a short one: %d %d", in[0], right_[0]);
         setp(DTIM, 64);
         draw();
         pixel(dx - 22, dy + 81, in);
         pixel(dx + 27, dy + 81, right_);
         CHECK(in[0] > 40 && right_[0] < 40, "the light hugs the smaller line: %d %d", in[0], right_[0]);
      }
      method_setImplementation(m, (IMP)real);
      g->destroy(P);
      [W close];
      P->destroy(P);

      /* a host without undo is told the state changed */
      P = f->create_plugin(f, &plain, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the cycles");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      g = P->get_extension(P, CLAP_EXT_GUI);
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw2 = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw2) && g->show(P), "cycle gui");
      V = W.contentView.subviews.firstObject;
      type("1/4", enter);
      CHECK(val(SPD) == 64 && val(MULT) == 3 && dirties == 1 && rescans == 1, "typed in a host without undo: dirty %d, %d rescans", dirties, rescans);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("pin")) {
   /* the LFO pin */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the pin");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "pin gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "pin parent/show");
      V = W.contentView.subviews.firstObject;
      flush();
      void (^grab)(int) = ^(int l) { mouse(NSEventTypeLeftMouseDown, 983 + 76 * l, 22, 0, 1); pump(); };
      void (^over)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) { mouse(NSEventTypeLeftMouseDragged, x, y, 0, 1); pump(); };
      void (^drop)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) { mouse(NSEventTypeLeftMouseUp, x, y, 0, 1); pump(); };
      BOOL (^points)(int, int, int) = ^BOOL(int l, int page, int dest) { return val(P_LFO + 8 * l) == page && val(P_LFO + 8 * l + 1) == dest; };
      int (^tab)(void) = ^int { return [[V valueForKey:@"_tab"] intValue]; };
      int (^dragging)(void) = ^int { return [[V valueForKey:@"_pin"] intValue] >= 0; };
      NSEvent *const escape = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                             characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53];
      BOOL (^esc)(void) = ^BOOL { const BOOL took = ![V performSelector:NSSelectorFromString(@"escape:") withObject:escape]; pump(); return took; };
      const NSRect column = NSMakeRect(1220, 0, 148, MT_GUI_H), row = NSMakeRect(0, 275, 1210, MT_GUI_H - 275), ptch = NSMakeRect(912, 19, 56, 22);
      const uint64_t rest = rectHash(NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H));
      const int lit = brightIn(column) + brightIn(row);
      undoSteps = undoCancels = begins = ends = values = rescans = hides = dirties = callbacks = 0;

      /* hovering a knob applies it at once, unknown to the host; dropping keeps it, as one undo step */
      CHECK(points(0, 0, 4), "LFO1 starts at PTCH 2OCT");
      grab(0);
      CHECK(dragging() && undoOpen == 1 && points(0, 0, 4), "grabbed");
      over(kx(1, 5), ky(5));
      CHECK(points(0, 2, 5), "over AMP VOL: %g %g", val(P_LFO), val(P_LFO + 1));
      CHECK(callbacks > 0, "DEST reads differently on another PAGE, and the host is not told");
      shot(dir, "20_pin");
      CHECK(blue(NSMakeRect(kx(1, 5) - 26, 250, 52, 12)) > 40, "the knob is not outlined");
      CHECK(blue(NSMakeRect(kx(1, 5) + 100, 60, 300, 180)) > 100, "no cable");
      CHECK(brightIn(column) + brightIn(row) < lit / 4, "the rest is not gray: %d of %d", brightIn(column) + brightIn(row), lit);
      CHECK(blue(ptch) > 50, "no PTCH spot");
      over(kx(3, 7), ky(7));
      CHECK(points(0, 4, 7), "over EFX DWID");
      flush();
      CHECK(!begins && !ends && !values && !rescans && !undoSteps, "the host hears of a hover: %d %d %d, %d rescans, %d steps", begins, ends, values, rescans, undoSteps);
      over(kx(2, 0), ky(0));
      drop(kx(2, 0), ky(0));
      flush();
      CHECK(!dragging() && points(0, 3, 0) && !values, "dropped on FILT BASE: %g %g", val(P_LFO), val(P_LFO + 1));
      CHECK(undoSteps == 1 && !undoOpen && !undoCancels && rescans == 1 && !strcmp(undoName, "LFO1 to FILT BASE"), "one step: %d, open %d, %d rescans, %s", undoSteps, undoOpen, rescans, undoName);
      CHECK(dirties == 0, "mark_dirty beside the undo step");
      /* dropped on nothing, it is as before; so is the editor */
      grab(0);
      over(kx(0, 3), ky(3));
      CHECK(points(0, 1, 3), "over SYN 1FB");
      over(4, 300);
      CHECK(points(0, 3, 0), "over nothing it is as before: %g %g", val(P_LFO), val(P_LFO + 1));
      over(kx(0, 3), ky(3));
      drop(4, 300);
      CHECK(points(0, 3, 0) && undoSteps == 1 && undoCancels == 1 && !undoOpen && rescans == 1, "dropped on nothing: %d steps, %d cancels, %d rescans", undoSteps, undoCancels, rescans);
      grab(0);
      over(kx(1, 5), ky(5));
      drop(kx(1, 5), ky(5));
      grab(0);
      over(940, 30);
      CHECK(points(0, 0, 4), "PTCH's spot takes DEST's default range");
      drop(940, 30);
      CHECK(points(0, 0, 4) && undoSteps == 3 && !strcmp(undoName, "LFO1 to PTCH"), "dropped on PTCH: %s", undoName);
      CHECK(rectHash(NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H)) == rest, "something of the drag stays drawn");
      /* dropped where it already was, nothing changed */
      grab(0);
      over(940, 30);
      drop(940, 30);
      CHECK(undoSteps == 3 && !undoOpen && rescans == 3, "a step for no change");
      setp(P_LFO + 1, 6);
      grab(0);
      over(kx(1, 5), ky(5));
      over(940, 30);
      CHECK(points(0, 0, 6), "PTCH keeps the range it had: %g", val(P_LFO + 1));
      drop(4, 300);
      CHECK(points(0, 0, 6), "and as before");
      setp(P_LFO + 1, 4);

      /* every knob of every page, from each LFO */
      for (int l = 0; l < 3; ++l)
         for (int page = 1; page <= 7; ++page)
            for (int k = 0; k < 8; ++k) {
               const int s = page <= 4 ? page - 1 : 4;
               grab(l);
               CHECK(tab() == l, "grabbing selects the tab");
               if (page > 4) { over(976 + 76 * (page - 5) + 50, 32); CHECK(tab() == page - 5 && points(l, 0, 4), "over LFO%d's tab: %d", page - 4, tab()); }
               over(kx(s, k), ky(k));
               CHECK(points(l, page, k), "LFO%d over page %d knob %d: %g %g", l + 1, page, k, val(P_LFO + 8 * l), val(P_LFO + 8 * l + 1));
               const int steps = undoSteps;
               drop(kx(s, k), ky(k));
               char want[64];
               clap_param_info_t pi;
               PA->get_info(P, (uint32_t)(8 * (page - 1) + k), &pi);
               snprintf(want, sizeof want, "LFO%d to %s", l + 1, pi.name);
               CHECK(points(l, page, k) && tab() == l && undoSteps == steps + 1 && !strcmp(undoName, want), "dropped: tab %d, %s", tab(), undoName);
               setp(P_LFO + 8 * l, 0);
               setp(P_LFO + 8 * l + 1, 4);
            }
      /* nothing else is a target, and nothing else is pressed by it */
      {
         const Buf before = save();
         const struct { CGFloat x, y; } no[] = {
            {1288, 12 + 24}, {setupX(0), SETUP_Y}, {setupX(1), SETUP_Y}, {1288, PATTERN_Y}, {1288, 12 + 53 * 3 + 24}, {1288, 12 + 53 * 4 + 24},
            {1288, 12 + 53 * 5 + 29}, {1288, 12 + 53 * 6 + 29}, {padx(0), PADY}, {966, 307}, {1094, 307}, {1174, 307}, {1174, 359},
            {960, 359}, {1007, 359}, {1065, 359}, {130, 27}, {850, 27}, {250, 7}, {-300, 100}, {700, 900}, {1013 + 40, 32}};
         grab(1);
         for (unsigned i = 0; i < sizeof no / sizeof no[0]; ++i) {
            over(kx(0, 0), ky(0));
            CHECK(points(1, 1, 0), "over a knob between");
            over(no[i].x, no[i].y);
            CHECK(points(1, 0, 4), "(%g, %g) is a target: %g %g", no[i].x, no[i].y, val(P_LFO + 8), val(P_LFO + 9));
         }
         drop(setupX(0), SETUP_Y);
         const Buf after = save();
         CHECK(before.n == after.n && !memcmp(before.d, after.d, before.n), "the drag pressed something");
         CHECK([[V valueForKey:@"_setup"] intValue] == -1 && [[V valueForKey:@"_keys"] boolValue], "the drag pressed a button");
      }
      /* a click on the handle is a click on the tab; the rest of the tab still slides */
      {
         const int steps = undoSteps;
         click(976 + 40, 32);
         grab(2);
         drop(983 + 152, 22);
         CHECK(tab() == 2 && points(2, 0, 4) && undoSteps == steps && !undoOpen, "a click on the handle: tab %d", tab());
         mouse(NSEventTypeLeftMouseDown, 976 + 30, 30, 0, 1);
         CHECK(!dragging() && !undoOpen && tab() == 0, "the tab itself grabs the pin");
         over(976 + 76 + 6, 22);
         CHECK(!dragging() && tab() == 1, "sliding over a handle");
         over(kx(2, 0), ky(0));
         drop(kx(2, 0), ky(0));
         CHECK(points(0, 0, 4) && points(1, 0, 4), "a slide assigned an LFO");
      }
      /* Esc puts it back and closes nothing; the rest of the drag does nothing */
      hideMode = 1;
      grab(0);
      over(kx(2, 1), ky(1));
      CHECK(points(0, 3, 1), "over FILT WDTH");
      {
         const int steps = undoSteps;
         CHECK(esc() && !dragging() && points(0, 0, 4) && !undoOpen && undoSteps == steps && !hides, "Esc in a drag: %d requests", hides);
         over(976 + 76 + 40, 32);
         CHECK(tab() == 0, "the rest of the drag slides the tabs");
         over(kx(1, 1), ky(1));
         drop(kx(1, 1), ky(1));
         CHECK(points(0, 0, 4) && undoSteps == steps && val(P_AMP + 1) == 0, "the rest of the drag");
         CHECK(esc() && hides == 1, "the next Esc");
      }
      /* closed or hidden in the middle, it was not dropped */
      grab(0);
      over(kx(2, 1), ky(1));
      g->hide(P);
      CHECK(!undoOpen && points(0, 0, 4) && !dragging(), "hidden in a drag: open %d, %g %g", undoOpen, val(P_LFO), val(P_LFO + 1));
      g->show(P);
      drop(kx(2, 1), ky(1));
      CHECK(points(0, 0, 4), "dropped after hiding");
      /* a scroll does not twist a knob under it */
      grab(0);
      over(kx(1, 2), ky(2));
      {
         const double dec = val(P_AMP + 2);
         scroll(kx(1, 2), ky(2), 200, 0, 0, NO);
         CHECK(val(P_AMP + 2) == dec, "a scroll in a drag");
      }
      drop(4, 300);

      /* while steps are held, it writes their locks, and the kit stays */
      right(padx(2), PADY);
      right(padx(5), PADY);
      grab(1);
      over(kx(1, 5), ky(5));
      CHECK(heard(2, P_LFO + 8) == 2 && heard(2, P_LFO + 9) == 5 && heard(5, P_LFO + 8) == 2 && heard(5, P_LFO + 9) == 5 && heard(3, P_LFO + 8) == -1 && points(1, 0, 4),
            "locks while over AMP VOL: %d %d", heard(2, P_LFO + 8), heard(2, P_LFO + 9));
      CHECK(lockv(2, P_LFO + 8) == -1 && lockv(5, P_LFO + 9) == -1, "a hover's locks are saved");
      over(4, 300);
      CHECK(heard(2, P_LFO + 8) == -1 && heard(2, P_LFO + 9) == -1 && heard(5, P_LFO + 9) == -1, "no lock over nothing");
      over(kx(1, 5), ky(5));
      {
         const int steps = undoSteps, scans = rescans;
         drop(kx(1, 5), ky(5));
         CHECK(undoSteps == steps + 1 && !undoOpen && rescans == scans && !strcmp(undoName, "Lock LFO2 to AMP VOL"), "the locks' step: %d, %s", undoSteps - steps, undoName);
      }
      CHECK(lockv(2, P_LFO + 8) == 2 && lockv(5, P_LFO + 9) == 5 && points(1, 0, 4), "locks after the drop");
      right(padx(5), PADY);
      /* locks of their own come back, each step's */
      grab(1);
      over(kx(3, 1), ky(1));
      CHECK(heard(2, P_LFO + 8) == 4 && heard(2, P_LFO + 9) == 1 && heard(5, P_LFO + 8) == 2, "a lock replaced");
      CHECK(esc() && lockv(2, P_LFO + 8) == 2 && lockv(2, P_LFO + 9) == 5 && [[V valueForKey:@"_heldLatch"] unsignedIntValue] == 1 << 2, "Esc puts the locks back, and only that");
      drop(4, 300);
      {
         const int steps = undoSteps;
         grab(1);
         over(kx(1, 5), ky(5));
         drop(kx(1, 5), ky(5));
         CHECK(undoSteps == steps && !undoOpen, "a step for the same locks");
      }
      /* a lock on PTCH keeps its own range */
      click(976 + 76 + 40, 32);
      setp(P_LFO + 9, 1);
      grab(1);
      over(940, 30);
      CHECK(heard(2, P_LFO + 8) == 0 && heard(2, P_LFO + 9) == 4, "a lock's PTCH: %d", heard(2, P_LFO + 9));
      drop(4, 300);
      setp(P_LFO + 9, 4);
      /* another hold in the middle ends it where it is, and the rest does nothing */
      grab(1);
      over(kx(2, 3), ky(3));
      right(padx(7), PADY);
      CHECK(!dragging() && !undoOpen && lockv(2, P_LFO + 8) == 3 && lockv(2, P_LFO + 9) == 3 && lockv(7, P_LFO + 8) == -1, "a hold in the middle: %d %d", lockv(2, P_LFO + 8), lockv(7, P_LFO + 8));
      over(kx(0, 1), ky(1));
      drop(kx(0, 1), ky(1));
      CHECK(lockv(2, P_LFO + 8) == 3 && lockv(2, P_LFO + 9) == 3 && lockv(7, P_LFO + 8) == -1 && val(P_SYN + 1) == 64, "the rest of that drag");
      right(padx(7), PADY);
      right(padx(2), PADY);
      /* a trig's key tapped during a drag is no tap */
      key(NSEventTypeKeyDown, 18);
      mouse(NSEventTypeLeftMouseDown, 983, 22, 0, 1);
      mouse(NSEventTypeLeftMouseUp, 983, 22, 0, 1);
      key(NSEventTypeKeyUp, 18);
      pump();
      CHECK(trigs() == 0, "the holds toggled a trig: %llx", (unsigned long long)trigs());
      /* the drag shows, and its end clears it, without the mouse moving */
      {
         Method m = class_getInstanceMethod(V.class, @selector(setNeedsDisplay:));
         void (*real)(id, SEL, BOOL) = (void *)method_getImplementation(m);
         __block int redraws = 0;
         method_setImplementation(m, imp_implementationWithBlock(^(id v, BOOL on) { redraws += on; real(v, @selector(setNeedsDisplay:), on); }));
         mouse(NSEventTypeLeftMouseDown, 983, 22, 0, 1);
         CHECK(redraws, "the drag's start is not drawn");
         redraws = 0;
         CHECK(esc() && redraws, "the drag's end is not drawn");
         method_setImplementation(m, (IMP)real);
         drop(983, 22);
      }
      /* the pointer is a closed hand while it holds the pin, an open one over a pin, and the arrow elsewhere */
      {
         NSCursor *const shut = NSCursor.closedHandCursor, *const open = NSCursor.openHandCursor, *const arrow = NSCursor.arrowCursor;
         BOOL (^pointer)(NSCursor *) = ^BOOL(NSCursor *c) { return NSCursor.currentCursor == c; };
         __block int resets = 0;
         Method m = class_getInstanceMethod(NSWindow.class, @selector(invalidateCursorRectsForView:));
         void (*real)(id, SEL, NSView *) = (void *)method_getImplementation(m);
         method_setImplementation(m, imp_implementationWithBlock(^(id w, NSView *v) { resets += v == V; real(w, @selector(invalidateCursorRectsForView:), v); }));
         NSMutableArray *rects = [NSMutableArray array];
         SEL add = @selector(addCursorRect:cursor:);
         CHECK(class_addMethod(V.class, add, imp_implementationWithBlock(^(id v, NSRect a, NSCursor *c) { (void)v; [rects addObject:@[[NSValue valueWithRect:a], c]]; }),
                               method_getTypeEncoding(class_getInstanceMethod(NSView.class, add))), "hook");
         NSArray *(^cursorRects)(void) = ^NSArray *{ [rects removeAllObjects]; [V resetCursorRects]; return [rects copy]; };
         NSArray *ring = @[@[[NSValue valueWithRect:NSMakeRect(977, 16, 13, 14)], open], @[[NSValue valueWithRect:NSMakeRect(1053, 16, 13, 14)], open],
                           @[[NSValue valueWithRect:NSMakeRect(1129, 16, 13, 14)], open]];
         NSArray *hold = @[@[[NSValue valueWithRect:V.bounds], shut]];
         CHECK([cursorRects() isEqual:ring], "an open hand over each ring");
         for (int l = 0; l < 3; ++l) {
            [arrow set];
            resets = 0;
            mouse(NSEventTypeLeftMouseDown, 983 + 76 * l, 22, 0, 1);
            CHECK(pointer(shut) && resets == 1 && [cursorRects() isEqual:hold], "no closed hand at the grab, %d resets", resets);
            [arrow set];   /* something else's pointer does not last */
            over(kx(1, 5), ky(5));
            CHECK(pointer(shut), "no closed hand over a knob");
            over(4, 300);
            CHECK(pointer(shut), "no closed hand over nothing");
            over(983 + 76 * l, 22);
            CHECK(pointer(shut), "no closed hand over the ring it came from");
            over(-300, 100);
            CHECK(pointer(shut), "no closed hand outside the window");
            resets = 0;
            drop(4, 300);
            CHECK(pointer(arrow) && resets == 1 && [cursorRects() isEqual:ring], "a hand after the drop, %d resets", resets);
         }
         grab(0);
         over(kx(1, 5), ky(5));
         CHECK(esc() && pointer(arrow) && [cursorRects() isEqual:ring], "a hand after Esc");
         over(kx(1, 2), ky(2));
         CHECK(pointer(arrow), "the rest of the drag has a hand");
         drop(4, 300);
         for (int l = 0; l < 3; ++l) {
            grab(0);
            drop(983 + 76 * l, 22);
            CHECK(pointer(open), "no open hand when let go over a ring");
         }
         grab(0);
         over(kx(1, 5), ky(5));
         right(padx(7), PADY);
         CHECK(!dragging() && pointer(arrow), "a hand after a hold ended it");
         right(padx(7), PADY);
         drop(4, 300);
         CHECK(points(0, 2, 5), "kept by the hold");
         setp(P_LFO, 0);
         setp(P_LFO + 1, 4);
         grab(0);
         over(kx(1, 5), ky(5));
         g->hide(P);
         CHECK(pointer(arrow), "a hand after hiding");
         g->show(P);
         [arrow set];
         over(kx(1, 5), ky(5));
         drop(kx(1, 5), ky(5));
         click(976 + 40, 32);
         CHECK(pointer(arrow), "a hand without a drag");
         class_replaceMethod(V.class, add, method_getImplementation(class_getInstanceMethod(NSView.class, add)), method_getTypeEncoding(class_getInstanceMethod(NSView.class, add)));
         method_setImplementation(m, (IMP)real);
      }
      /* a lock sounding on PAGE gives way to the pin, as to a knob */
      {
         const MtUi *ui = *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_ui")));
         CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
         process(NULL, 2.0 / 4, true);
         process(NULL, 2.0 / 4 + 0.01, true);
         CHECK(ui->active[P_LFO + 8] == 3, "step 3's lock sounds: %d", ui->active[P_LFO + 8]);
         grab(1);
         over(kx(1, 5), ky(5));
         CHECK(ui->active[P_LFO + 8] == -1 && ui->active[P_LFO + 9] == -1, "the lock sounds on under the pin: %d", ui->active[P_LFO + 8]);
         drop(4, 300);
         process(NULL, 0, false);
         /* and it is heard: LFO1 at its deepest swings a held note's level while it hovers on AMP VOL */
         double (^swing)(void) = ^double(void) {
            double lo = 1e9, hi = 0;
            for (int i = 0; i < 60; ++i) {
               process(NULL, 0, false);
               double e = 1e-9;
               for (int k = 0; k < 256; ++k) e += outL[k] * outL[k];
               if (i >= 8) { lo = fmin(lo, e); hi = fmax(hi, e); }   /* past the last setting's tail */
            }
            return sqrt(hi / lo);
         };
         setp(P_AMP + 2, 127);
         setp(P_LFO + 4, 6);
         setp(P_LFO + 7, 127);
         setp(P_LFO + 1, 0);
         const clap_event_note_t on = {{sizeof on, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 60, 1.0};
         process(&on.header, 0, false);
         grab(0);
         const double still = swing();
         over(kx(1, 5), ky(5));
         const double heard = swing();
         over(4, 300);
         const double after = swing();
         CHECK(still < 3 && heard > 10 && after < 3, "the hover is not heard: level swings %.2f, %.2f over AMP VOL, %.2f after", still, heard, after);
         drop(4, 300);
         P->stop_processing(P);
         P->deactivate(P);
      }
      /* a setup window covers the tabs */
      click(setupX(0), SETUP_Y);
      grab(0);
      CHECK(!dragging() && !undoOpen, "a pin grabbed under a setup window");
      drop(983, 22);
      CHECK([[V valueForKey:@"_setup"] intValue] == -1, "the click outside closes it");
      g->destroy(P);
      [W close];
      P->destroy(P);

      /* closing the editor in a drag; a host without undo; an unused knob */
      P = f->create_plugin(f, &plain, "works.reconstruction.monoextra.phaser");
      CHECK(P && P->init(P), "create PHASER for the pin");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      g = P->get_extension(P, CLAP_EXT_GUI);
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw2 = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw2) && g->show(P), "PHASER gui");
      V = W.contentView.subviews.firstObject;
      dirties = rescans = 0;
      grab(0);
      over(kx(0, 5), ky(5));
      CHECK(points(0, 1, 5), "over PHASER's WID");
      over(kx(0, 6), ky(6));
      CHECK(points(0, 0, 4), "an unused knob is a target: %g %g", val(P_LFO), val(P_LFO + 1));
      over(kx(0, 0), ky(0));
      drop(kx(0, 0), ky(0));
      CHECK(points(0, 1, 0) && dirties == 1 && rescans == 1, "dropped in a host without undo: dirty %d, %d rescans", dirties, rescans);
      grab(0);
      over(kx(0, 1), ky(1));
      CHECK(points(0, 1, 1), "over PHASER's second knob");
      g->destroy(P);
      V = nil;
      CHECK(points(0, 1, 0) && dirties == 1, "destroyed in a drag: %g %g", val(P_LFO), val(P_LFO + 1));
      [W close];
      P->destroy(P);
      hides = hideMode = 0;
   }
   }

   if (part("loose pin")) {
   /* the LFO pin by a right-click (or ctrl-click): it follows the mouse with no button held, until a press on a knob */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the loose pin");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "loose pin gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "loose pin parent/show");
      V = W.contentView.subviews.firstObject;
      flush();
      enum { PAGE = P_LFO, DEST = P_LFO + 1 };
      const NSEventModifierFlags ctrl = NSEventModifierFlagControl;
      NSEvent *(^event)(NSEventType, CGFloat, CGFloat) = ^NSEvent *(NSEventType t, CGFloat x, CGFloat y) {
         return [NSEvent mouseEventWithType:t location:at(x, y) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0];
      };
      void (^take)(int) = ^(int l) { right(983 + 76 * l, 22); };
      void (^move)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) { [V mouseMoved:event(NSEventTypeMouseMoved, x, y)]; pump(); };
      void (^leave)(void) = ^{ [V mouseExited:event(NSEventTypeMouseMoved, -5, 100)]; pump(); };
      void (^press)(CGFloat, CGFloat, int) = ^(CGFloat x, CGFloat y, int clicks) { mouse(NSEventTypeLeftMouseDown, x, y, 0, clicks); pump(); };
      void (^let)(CGFloat, CGFloat) = ^(CGFloat x, CGFloat y) { mouse(NSEventTypeLeftMouseUp, x, y, 0, 1); pump(); };
      BOOL (^points)(int, int, int) = ^BOOL(int l, int page, int dest) { return val(PAGE + 8 * l) == page && val(DEST + 8 * l) == dest; };
      int (^pin)(void) = ^int { return [[V valueForKey:@"_pin"] intValue]; };
      int (^tab)(void) = ^int { return [[V valueForKey:@"_tab"] intValue]; };
      unsigned (^latched)(void) = ^unsigned { return [[V valueForKey:@"_heldLatch"] unsignedIntValue]; };
      NSTextField *(^field)(void) = ^NSTextField *(void) {
         for (NSView *v in V.subviews) if ([v isKindOfClass:NSTextField.class]) return (NSTextField *)v;
         return nil;
      };
      NSEvent *const escape = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                             characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53];
      BOOL (^esc)(void) = ^BOOL { const BOOL took = ![V performSelector:NSSelectorFromString(@"escape:") withObject:escape]; pump(); return took; };
      void (^reset)(void) = ^{ for (int l = 0; l < 3; ++l) { setp(PAGE + 8 * l, 0); setp(DEST + 8 * l, 4); } flush(); undoSteps = undoCancels = begins = ends = values = rescans = dirties = hides = 0; };
      NSCursor *const shut = NSCursor.closedHandCursor, *const arrow = NSCursor.arrowCursor;
      const NSRect all = NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H);
      const uint64_t rest = rectHash(all);
      reset();

      /* any right-click selects the window, the second of two that undo each other as well; a ctrl-click is a left click, macOS's to handle */
      {
         Method isActive = class_getInstanceMethod(NSApplication.class, @selector(isActive)), isKey = class_getInstanceMethod(NSWindow.class, @selector(isKeyWindow));
         __block BOOL active, key;
         IMP wasActive = method_setImplementation(isActive, imp_implementationWithBlock(^BOOL(id a) { (void)a; return active; }));
         IMP wasKey = method_setImplementation(isKey, imp_implementationWithBlock(^BOOL(id w) { return w == W && key; }));
         const NSPoint spots[] = {{983, 22}, {padx(4), PADY}, {1041, SCALEY}, {kx(2, 0), ky(0)}, {4, 300}};
         for (int s = 0; s < 5; ++s)
            for (int had = 0; had < 8; ++had) {   /* twice each: not selected, the app active, both, the window's own idea only */
               active = had & 2;
               key = had & 4;
               activates = fronts = 0;
               right(spots[s].x, spots[s].y);
               CHECK(activates == !active && fronts == !key, "a right-click at %g %g, active %d, key %d: activated %d, selected %d", spots[s].x, spots[s].y, active, key, activates, fronts);
            }
         active = key = NO;
         activates = fronts = 0;
         for (int n = 0; n < 2; ++n)
            for (int s = 0; s < 3; ++s) { mouse(NSEventTypeLeftMouseDown, spots[s].x, spots[s].y, ctrl, 1); mouse(NSEventTypeLeftMouseUp, spots[s].x, spots[s].y, ctrl, 1); pump(); }
         CHECK(!activates && !fronts, "a ctrl-click: activated %d, selected %d", activates, fronts);
         method_setImplementation(isActive, wasActive);
         method_setImplementation(isKey, wasKey);
         CHECK(pin() == -1 && ![[V valueForKey:@"_pageSel"] boolValue] && ![[V valueForKey:@"_heldLatch"] unsignedIntValue], "all undone");
         reset();
      }

      /* taken, it hangs on the mouse: no button, no gesture, no undo change kept open */
      click(976 + 76 * 2 + 40, 32);
      for (int l = 0; l < 3; ++l) {
         fronts = 0;
         take(l);
         CHECK(pin() == l && tab() == l && fronts == 1 && NSCursor.currentCursor == shut, "LFO%d taken: pin %d, tab %d, selected %d", l + 1, pin(), tab(), fronts);
         CHECK(!undoOpen && !undoSteps && !undoCancels && points(l, 0, 4), "an undo change open while it hangs");
         CHECK(esc() && pin() == -1 && !undoCancels && !hides, "Esc puts it back and closes nothing: %d requests", hides);
      }
      take(0);
      mouse(NSEventTypeRightMouseUp, 983, 22, 0, 1);
      let(983, 22);
      CHECK(pin() == 0, "a release ended it");
      move(kx(1, 5), ky(5));
      CHECK(pin() == 0 && points(0, 2, 5), "over AMP VOL: %g %g", val(PAGE), val(DEST));
      flush();
      CHECK(!begins && !values && !rescans && !undoSteps && !undoOpen, "the host hears of a hover");
      CHECK(blue(NSMakeRect(kx(1, 5) - 26, 250, 52, 12)) > 40 && blue(NSMakeRect(kx(1, 5) + 100, 60, 300, 180)) > 100, "no outline or cable");
      shot(dir, "24_pin_loose");
      move(kx(1, 5), 52 + 106 + 87);
      CHECK([[V valueForKey:@"_hover"] intValue] == -1, "a value lights up under it");
      /* out of the window it is over nothing; back in, it goes on */
      [shut set];
      leave();
      CHECK(pin() == 0 && points(0, 0, 4) && NSCursor.currentCursor == arrow, "outside: %g %g", val(PAGE), val(DEST));
      move(kx(3, 7), ky(7));
      CHECK(points(0, 4, 7) && NSCursor.currentCursor == shut, "back in, over EFX DWID");
      move(4, 300);
      CHECK(pin() == 0 && points(0, 0, 4), "over nothing it is as before");

      /* a press on a knob drops it there at once; the rest of that press twists nothing */
      move(kx(2, 1), ky(1));
      const double wdth = val(P_FILT + 1);
      press(kx(2, 1), ky(1), 1);
      flush();
      CHECK(pin() == -1 && points(0, 3, 1) && tab() == 0, "pressed on FILT WDTH: pin %d, %g %g", pin(), val(PAGE), val(DEST));
      CHECK(undoSteps == 1 && rescans == 1 && !undoOpen && !undoCancels && !begins && !values && !dirties && !strcmp(undoName, "LFO1 to FILT WDTH"), "one step: %d, %d rescans, %s", undoSteps, rescans, undoName);
      CHECK(savedv(&made, PAGE) == 3 && savedv(&made, DEST) == 1, "the undo step holds the old destination: %g %g", savedv(&made, PAGE), savedv(&made, DEST));
      for (int k = 1; k <= 4; ++k) mouse(NSEventTypeLeftMouseDragged, kx(2, 1), ky(1) - 20 * k, 0, 1);
      let(kx(2, 1), ky(1) - 80);
      flush();
      CHECK(val(P_FILT + 1) == wdth && points(0, 3, 1) && !begins && !values && undoSteps == 1 && NSCursor.currentCursor == arrow, "the press's drag: %g", val(P_FILT + 1));
      /* nor does the second press of a double-click on the knob; a click after it is a click again */
      setp(P_FILT + 4, 20);
      {
         const CGFloat y = ky(4);
         reset();
         take(1);
         move(kx(2, 4), y);
         press(kx(2, 4), y, 1);
         let(kx(2, 4), y);
         press(kx(2, 4), y, 2);
         mouse(NSEventTypeLeftMouseDragged, kx(2, 4), y - 60, 0, 2);
         let(kx(2, 4), y - 60);
         flush();
         CHECK(points(1, 3, 4) && val(P_FILT + 4) == 20 && !field() && !begins && undoSteps == 1, "a double-click where it dropped: ATK %g, %d gestures", val(P_FILT + 4), begins);
      }
      /* a knob's value line is not the knob (the user, 2026-12-04): a press and a double-click there drop nothing, and Esc puts it back */
      {
         const CGFloat y = 52 + 106 + 87;
         reset();
         take(1);
         move(kx(2, 4), y);
         press(kx(2, 4), y, 1);
         let(kx(2, 4), y);
         press(kx(2, 4), y, 2);
         let(kx(2, 4), y);
         flush();
         CHECK(pin() == 1 && points(1, 0, 4) && val(P_FILT + 4) == 20 && !field() && !undoSteps, "a press on a value line: pin %d, %g %g", pin(), val(PAGE + 8), val(DEST + 8));
         esc();
         CHECK(pin() == -1 && points(1, 0, 4) && !undoSteps, "Esc after a press on a value line: pin %d", pin());
      }
      dbl(kx(2, 4), 52 + 106 + 87);
      CHECK(field(), "a later double-click types again");
      [(NSTextView *)field().currentEditor doCommandBySelector:@selector(cancelOperation:)];
      pump();
      dbl(kx(2, 4), ky(4));
      CHECK(val(P_FILT + 4) == 0, "and resets: %g", val(P_FILT + 4));
      /* a press anywhere else does nothing, and it hangs on */
      reset();
      const Buf before = save();
      {
         const struct { CGFloat x, y; } no[] = {
            {1288, 12 + 24}, {setupX(0), SETUP_Y}, {setupX(1), SETUP_Y}, {1288, PATTERN_Y}, {1288, 12 + 53 * 3 + 24}, {1288, 12 + 53 * 4 + 24}, {1288, 12 + 53 * 5 + 29}, {1288, 12 + 53 * 6 + 29},
            {padx(0), PADY}, {966, 307}, {1094, 307}, {1174, 307}, {1174, 359}, {960, 359}, {1007, 359}, {1065, 359}, {130, 27}, {850, 27}, {250, 7}, {4, 300}, {983, 22}, {983 + 76, 22}, {976 + 40, 32}};
         take(0);
         for (unsigned i = 0; i < sizeof no / sizeof no[0]; ++i) {
            move(kx(1, 2), ky(2));
            CHECK(points(0, 2, 2), "over a knob between");
            press(no[i].x, no[i].y, 1);
            CHECK(pin() == 0 && points(0, 0, 4), "a press at (%g, %g): pin %d, %g %g", no[i].x, no[i].y, pin(), val(PAGE), val(DEST));
            mouse(NSEventTypeLeftMouseDragged, no[i].x, no[i].y - 30, 0, 1);
            let(no[i].x, no[i].y - 30);
            CHECK(pin() == 0, "its release ended it");
         }
         const Buf after = save();
         CHECK(before.n == after.n && !memcmp(before.d, after.d, before.n) && trigs() == 0, "a press beside the knobs pressed something");
         CHECK([[V valueForKey:@"_setup"] intValue] == -1 && [[V valueForKey:@"_keys"] boolValue] && !undoSteps && !begins && !latched(), "a press pressed a button");
         /* held down there and dragged onto a knob it still needs its own press */
         press(4, 300, 1);
         mouse(NSEventTypeLeftMouseDragged, kx(1, 3), ky(3), 0, 1);
         CHECK(pin() == 0 && points(0, 2, 3), "dragged onto AMP REL");
         let(kx(1, 3), ky(3));
         CHECK(pin() == 0 && !undoSteps, "the release dropped it");
         scroll(kx(1, 3), ky(3), 200, 0, 0, NO);
         CHECK(val(P_AMP + 3) == 64 && pin() == 0, "a scroll under it");
         esc();
      }
      CHECK(rectHash(all) == rest, "something of it stays drawn");
      /* PTCH's spot and another LFO's knobs, by its tab */
      setp(PAGE, 2);
      setp(DEST, 5);
      flush();
      undoSteps = 0;
      take(0);
      press(940, 30, 1);
      let(940, 30);
      CHECK(pin() == -1 && points(0, 0, 4) && undoSteps == 1 && !strcmp(undoName, "LFO1 to PTCH"), "pressed on PTCH: %s", undoName);
      take(0);
      move(976 + 76 + 40, 32);
      CHECK(tab() == 1 && pin() == 0, "LFO2's tab");
      press(kx(4, 7), ky(7), 1);
      let(kx(4, 7), ky(7));
      CHECK(points(0, 6, 7) && tab() == 0 && !strcmp(undoName, "LFO1 to LFO2 DPTH"), "LFO1 on LFO2's DPTH: %g %g, %s", val(PAGE), val(DEST), undoName);
      /* where it already was: no step */
      undoSteps = undoCancels = rescans = 0;
      take(0);
      move(976 + 76 + 40, 32);
      press(kx(4, 7), ky(7), 1);
      let(kx(4, 7), ky(7));
      CHECK(pin() == -1 && points(0, 6, 7) && !undoSteps && !rescans && !undoCancels, "a step for no change");
      reset();

      /* a right-click puts it back, wherever, and presses nothing; on another pin it takes that one */
      const struct { CGFloat x, y; } back[] = {{4, 300}, {kx(1, 2), ky(2)}, {padx(4), PADY}, {983, 22}, {setupX(0), SETUP_Y}, {976 + 40, 32}, {976 + 76 + 40, 32}, {940, 30}};
      for (unsigned i = 0; i < sizeof back / sizeof back[0]; ++i) {
         take(0);
         move(kx(1, 2), ky(2));
         CHECK(points(0, 2, 2), "over AMP DEC");
         right(back[i].x, back[i].y);
         CHECK(pin() == -1 && points(0, 0, 4) && !undoSteps && !latched(), "a right-click at (%g, %g): pin %d, latched %x", back[i].x, back[i].y, pin(), latched());
         CHECK(NSCursor.currentCursor == (back[i].x == 983 ? NSCursor.openHandCursor : arrow), "the pointer after a right-click at (%g, %g)", back[i].x, back[i].y);
      }
      take(0);
      move(kx(1, 2), ky(2));
      take(2);
      CHECK(pin() == 2 && tab() == 2 && points(0, 0, 4) && points(2, 0, 4), "from LFO1's pin to LFO3's: %d", pin());
      press(kx(1, 2), ky(2), 1);
      let(kx(1, 2), ky(2));
      CHECK(points(2, 2, 2) && points(0, 0, 4) && undoSteps == 1 && !strcmp(undoName, "LFO3 to AMP DEC"), "LFO3 dropped: %s", undoName);
      reset();
      /* the rest of the tab is no pin */
      right(976 + 40, 32);
      CHECK(pin() == -1, "a right-click on the tab");
      /* ctrl-click is a right-click, for taking it and for putting it back */
      mouse(NSEventTypeLeftMouseDown, 983 + 76, 22, ctrl, 1);
      mouse(NSEventTypeLeftMouseDragged, 983 + 90, 60, ctrl, 1);
      mouse(NSEventTypeLeftMouseUp, 983 + 90, 60, ctrl, 1);
      pump();
      CHECK(pin() == 1 && tab() == 1 && !undoOpen, "ctrl-click: pin %d", pin());
      move(kx(0, 2), ky(2));
      CHECK(points(1, 1, 2), "over SYN 1ENV");
      mouse(NSEventTypeLeftMouseDown, kx(0, 2), ky(2), ctrl, 1);
      mouse(NSEventTypeLeftMouseUp, kx(0, 2), ky(2), ctrl, 1);
      pump();
      CHECK(pin() == -1 && points(1, 0, 4) && !undoSteps, "ctrl-click puts it back: %g %g", val(PAGE + 8), val(DEST + 8));
      mouse(NSEventTypeLeftMouseDown, 983, 22, ctrl, 1);
      mouse(NSEventTypeLeftMouseUp, 983, 22, ctrl, 1);
      press(kx(0, 2), ky(2), 1);
      let(kx(0, 2), ky(2));
      CHECK(points(0, 1, 2) && undoSteps == 1, "taken by ctrl-click, dropped by a click");
      /* ctrl-click beside the pin is a click on the tab */
      reset();
      mouse(NSEventTypeLeftMouseDown, 976 + 76 * 2 + 40, 32, ctrl, 1);
      mouse(NSEventTypeLeftMouseUp, 976 + 76 * 2 + 40, 32, ctrl, 1);
      pump();
      CHECK(pin() == -1 && tab() == 2, "ctrl-click on the tab");
      /* moved with the right button still down */
      mouse(NSEventTypeRightMouseDown, 983, 22, 0, 1);
      [V rightMouseDragged:event(NSEventTypeRightMouseDragged, kx(3, 4), ky(4))];
      pump();
      CHECK(pin() == 0 && points(0, 4, 4), "right-dragged to EFX DSND: %g %g", val(PAGE), val(DEST));
      mouse(NSEventTypeRightMouseUp, kx(3, 4), ky(4), 0, 1);
      CHECK(pin() == 0, "the right release");
      esc();
      {
         const Buf none_ = save();
         [V rightMouseDragged:event(NSEventTypeRightMouseDragged, kx(3, 4), ky(4))];
         const Buf moved = save();
         CHECK(pin() == -1 && !memcmp(none_.d, moved.d, none_.n), "a right-drag without it");
      }
      /* during another press it is not taken */
      mouse(NSEventTypeLeftMouseDown, kx(1, 5), ky(5), 0, 1);
      take(0);
      CHECK(pin() == -1, "taken while a knob is held");
      mouse(NSEventTypeLeftMouseUp, kx(1, 5), ky(5), 0, 1);
      mouse(NSEventTypeLeftMouseDown, 983, 22, 0, 1);
      right(padx(2), PADY);
      CHECK(pin() == -1 && latched() == 1 << 2, "a drag's right-click still latches");
      right(padx(2), PADY);
      let(983, 22);
      /* under a setup window there is no pin */
      click(setupX(0), SETUP_Y);
      take(0);
      CHECK(pin() == -1 && [[V valueForKey:@"_setup"] intValue] == 0, "taken under a setup window");
      click(setupX(0), SETUP_Y);
      /* a value being typed is taken as it starts */
      dbl(kx(1, 6), 52 + 106 + 87);
      CHECK(field(), "PAN's field");
      [(NSTextView *)field().currentEditor insertText:@"7" replacementRange:((NSTextView *)field().currentEditor).selectedRange];
      take(0);
      CHECK(!field() && val(P_AMP + 6) == 71 && pin() == 0, "the typed value: %g", val(P_AMP + 6));
      esc();
      setp(P_AMP + 6, 64);

      /* held steps: their locks */
      reset();
      right(padx(2), PADY);
      right(padx(5), PADY);
      take(1);
      move(kx(1, 5), ky(5));
      CHECK(lockv(2, PAGE + 8) == -1 && [[V valueForKey:@"_pin"] intValue] == 1, "a hover's locks are saved");
      {
         CHECK(heard(2, PAGE + 8) == 2 && heard(5, DEST + 8) == 5 && points(1, 0, 4), "but heard: %d %d", heard(2, PAGE + 8), heard(5, DEST + 8));
         press(kx(1, 5), ky(5), 1);
         let(kx(1, 5), ky(5));
         CHECK(lockv(2, PAGE + 8) == 2 && lockv(2, DEST + 8) == 5 && lockv(5, PAGE + 8) == 2 && lockv(3, PAGE + 8) == -1 && points(1, 0, 4), "locked: %d %d", lockv(2, PAGE + 8), lockv(2, DEST + 8));
         CHECK(undoSteps == 1 && !rescans && !strcmp(undoName, "Lock LFO2 to AMP VOL") && (int8_t)made.d[LOCKS + 2 * UI_LOCKS + PAGE + 8] == 2, "the locks' step: %d, %s", undoSteps, undoName);
         CHECK(val(P_AMP + 5) == 64 && lockv(2, P_AMP + 5) == -1, "the press locked the knob itself");
         /* the second press of a double-click locks nothing either */
         take(1);
         press(kx(3, 1), ky(1), 1);
         let(kx(3, 1), ky(1));
         press(kx(3, 1), ky(1), 2);
         let(kx(3, 1), ky(1));
         CHECK(lockv(2, PAGE + 8) == 4 && lockv(2, P_EFX + 1) == -1, "a double-click locked the knob: %d", lockv(2, P_EFX + 1));
         /* a saved hover over a lock is the lock it was, each step's own, and the kit's is the kit's */
         right(padx(2), PADY);
         take(1);
         press(kx(2, 6), ky(6), 1);
         let(kx(2, 6), ky(6));
         right(padx(2), PADY);
         take(1);
         move(kx(0, 3), ky(3));
         CHECK(heard(5, PAGE + 8) == 1 && heard(2, PAGE + 8) == 1, "over SYN 1FB");
         CHECK(lockv(5, PAGE + 8) == 3 && lockv(5, DEST + 8) == 6 && lockv(2, PAGE + 8) == 4 && lockv(2, DEST + 8) == 1, "saved over locks: %d %d, %d %d", lockv(5, PAGE + 8), lockv(5, DEST + 8), lockv(2, PAGE + 8), lockv(2, DEST + 8));
         {
            const Buf b = save();
            CHECK(savedv(&b, PAGE + 8) == 0 && savedv(&b, DEST + 8) == 4, "the kit saved: %g %g", savedv(&b, PAGE + 8), savedv(&b, DEST + 8));
         }
         /* another hold ends it where it is */
         right(padx(5), PADY);
         CHECK(pin() == -1 && lockv(5, PAGE + 8) == 3 && latched() == (1 << 2 | 1 << 5), "a right-click put it back: pin %d, latched %x", pin(), latched());
         take(1);
         move(kx(0, 3), ky(3));
         key(NSEventTypeKeyDown, 18);
         pump();
         CHECK(pin() == -1 && lockv(5, PAGE + 8) == 1 && lockv(0, PAGE + 8) == -1, "a trig key meanwhile: pin %d, %d", pin(), lockv(5, PAGE + 8));
         key(NSEventTypeKeyUp, 18);
         right(padx(2), PADY);
         right(padx(5), PADY);
         while (trigs()) click(padx(0), PADY);
      }
      reset();

      /* what only hovers is not saved, by this pin or a dragged one */
      for (int loose = 0; loose < 2; ++loose) {
         if (loose) take(2); else { mouse(NSEventTypeLeftMouseDown, 983 + 152, 22, 0, 1); pump(); }
         if (loose) move(kx(2, 0), ky(0)); else { mouse(NSEventTypeLeftMouseDragged, kx(2, 0), ky(0), 0, 1); pump(); }
         CHECK(points(2, 3, 0), "over FILT BASE");
         const Buf b = save();
         CHECK(savedv(&b, PAGE + 16) == 0 && savedv(&b, DEST + 16) == 4 && savedv(&b, PAGE) == 0, "saved while it hovers: %g %g", savedv(&b, PAGE + 16), savedv(&b, DEST + 16));
         CHECK(points(2, 3, 0), "and it hovers on");
         if (loose) press(kx(2, 0), ky(0), 1);
         let(kx(2, 0), ky(0));
         const Buf d = save();
         CHECK(savedv(&d, PAGE + 16) == 3 && savedv(&d, DEST + 16) == 0 && savedv(&made, PAGE + 16) == 3, "saved once dropped: %g %g", savedv(&d, PAGE + 16), savedv(&d, DEST + 16));
         reset();
      }
      /* a state loaded meanwhile (the host's undo) stays; the pin is gone, and what it knew is not put back */
      for (int loose = 0; loose < 2; ++loose) {
         setp(PAGE, 1);
         setp(DEST, 6);
         setp(P_AMP + 1, 33);
         Buf old = save();
         setp(PAGE, 4);
         setp(DEST, 2);
         setp(P_AMP + 1, 0);
         if (loose) take(0); else { mouse(NSEventTypeLeftMouseDown, 983, 22, 0, 1); pump(); }
         if (loose) move(kx(2, 0), ky(0)); else { mouse(NSEventTypeLeftMouseDragged, kx(2, 0), ky(0), 0, 1); pump(); }
         clap_istream_t is = {&old, r};
         CHECK(points(0, 3, 0) && ((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is), "load");
         CHECK(pin() == -1 && points(0, 1, 6) && val(P_AMP + 1) == 33 && !undoOpen, "loaded under it: pin %d, %g %g", pin(), val(PAGE), val(DEST));
         CHECK(!undoSteps && rescans == 1, "a load made %d undo steps, %d rescans", undoSteps, rescans);
         const Buf b = save();
         CHECK(savedv(&b, PAGE) == 1, "and saved: %g", savedv(&b, PAGE));
         move(kx(1, 1), ky(1));
         mouse(NSEventTypeLeftMouseDragged, kx(1, 1), ky(1), 0, 1);
         let(kx(1, 1), ky(1));
         CHECK(points(0, 1, 6) && NSCursor.currentCursor != shut, "the rest of it: %g %g", val(PAGE), val(DEST));
         setp(P_AMP + 1, 0);
         reset();
      }
      /* a state loaded without one changes nothing of the editor's */
      click(976 + 76 + 40, 32);
      Buf same = save();
      clap_istream_t is = {&same, r};
      CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is) && tab() == 1, "a load moved the tab to %d", tab());
      click(976 + 40, 32);

      /* a window losing the focus leaves it hanging; hiding puts it back */
      take(0);
      move(kx(2, 0), ky(0));
      [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
      pump();
      CHECK(pin() == 0 && points(0, 3, 0), "another window took the focus");
      g->hide(P);
      CHECK(pin() == -1 && points(0, 0, 4) && !undoSteps && !undoOpen, "hidden: %g %g", val(PAGE), val(DEST));
      g->show(P);
      move(kx(2, 0), ky(0));
      press(kx(2, 0), ky(0), 1);
      let(kx(2, 0), ky(0));
      CHECK(points(0, 0, 4), "pressed after hiding");
      take(0);
      move(kx(2, 0), ky(0));
      g->destroy(P);
      V = nil;
      CHECK(points(0, 0, 4), "destroyed while it hangs: %g %g", val(PAGE), val(DEST));
      const Buf last = save();
      CHECK(savedv(&last, PAGE) == 0, "saved after it");
      [W close];
      P->destroy(P);

      /* a host without undo; an unused knob; a state loaded with no editor */
      P = f->create_plugin(f, &plain, "works.reconstruction.monoextra.phaser");
      CHECK(P && P->init(P), "create PHASER for the loose pin");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      Buf fresh = save();
      clap_istream_t fs = {&fresh, r};
      CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &fs), "load without an editor");
      g = P->get_extension(P, CLAP_EXT_GUI);
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw2 = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw2) && g->show(P), "PHASER gui");
      V = W.contentView.subviews.firstObject;
      dirties = rescans = 0;
      take(0);
      press(kx(0, 6), ky(6), 1);
      let(kx(0, 6), ky(6));
      CHECK(pin() == 0 && points(0, 0, 4), "pressed on an unused knob: pin %d", pin());
      press(kx(0, 5), ky(5), 1);
      let(kx(0, 5), ky(5));
      CHECK(pin() == -1 && points(0, 1, 5) && dirties == 1 && rescans == 1, "in a host without undo: dirty %d, %d rescans", dirties, rescans);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
      hides = hideMode = 0;
   }
   }

   if (part("pages")) {
   /* page copy: a right-click on a page selects it, and its CPY, PST and PST LOCKS appear */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the pages");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "page gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "page parent/show");
      V = W.contentView.subviews.firstObject;
      flush();
      enum { CPY, PST, LCK };
      const NSRect buttons[3] = {NSMakeRect(994, 325, 30, 18), NSMakeRect(1028, 325, 30, 18), NSMakeRect(1062, 325, 62, 18)};
      const NSRect *const btn = buttons;
      const CGFloat rowY = 359;
      CGFloat (^px)(int) = ^CGFloat(int k) { return 1041 + 24 * k; };
      void (^sel)(int) = ^(int k) { right(px(k), rowY); };
      void (^page)(int) = ^(int k) { click(px(k), rowY); };
      void (^press)(int) = ^(int b) { click(NSMidX(btn[b]), NSMidY(btn[b])); };
      int (^shown)(void) = ^int { return [[V valueForKey:@"_page"] intValue]; };
      BOOL (^selected)(void) = ^BOOL { return [[V valueForKey:@"_pageSel"] boolValue]; };
      void (^load)(Buf) = ^(Buf b) {
         b.pos = 0;
         clap_istream_t is = {&b, r};
         CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is), "load");
         pump();
      };
      /* a pattern with every page different: trigs, locks on trigs and trigless locks, on every one of the 56 */
      Buf full = save();
      srand(7);
      for (int t = 0; t < UI_STEPS; ++t)
         for (int i = 0; i < UI_LOCKS; ++i) full.d[LOCKS + t * UI_LOCKS + i] = rand() % 3 ? 0xff : (uint8_t)(rand() % 5);
      for (int b = 0; b < 8; ++b) full.d[PAT + b] = (uint8_t)(rand() >> 5);
      full.d[PAT + 8] = 64;
      /* the pattern as it should be after page a's contents went onto page b */
      Buf (^pasted)(Buf, Buf, int, int, BOOL) = ^Buf(Buf now, Buf from, int a, int b, BOOL locksOnly) {
         memcpy(now.d + LOCKS + 16 * b * UI_LOCKS, from.d + LOCKS + 16 * a * UI_LOCKS, 16 * UI_LOCKS);
         if (!locksOnly) memcpy(now.d + PAT + 2 * b, from.d + PAT + 2 * a, 2);
         return now;
      };
      void (^is)(Buf, const char *) = ^(Buf want, const char *what) {
         const Buf got = save();
         for (uint64_t i = 0; i < got.n; ++i) CHECK(got.d[i] == want.d[i], "%s: byte %llu is %d, not %d", what, (unsigned long long)i, got.d[i], want.d[i]);
      };
      load(full);
      undoSteps = undoCancels = dirties = begins = values = rescans = 0;

      /* nothing there until a page is selected */
      for (int b = 0; b < 3; ++b) {
         CHECK(!brightIn(btn[b]), "button %d is drawn with no page selected", b);
         press(b);
      }
      is(full, "a press where the buttons would be");
      sel(1);
      CHECK(selected() && shown() == 1, "a right-click selects and shows the page: %d, page %d", selected(), shown());
      const int grayPst = brightIn(btn[PST]), grayLck = brightIn(btn[LCK]), litCpy = brightIn(btn[CPY]);
      CHECK(litCpy > 30 && grayPst < litCpy && !undoSteps, "CPY is lit, PST gray: %d %d", litCpy, grayPst);
      CHECK(amber(NSMakeRect(px(1) - 11, 346, 22, 26)) > 100 && !amber(NSMakeRect(px(0) - 11, 346, 22, 26)), "the selected page's button is not amber");
      press(PST);
      press(LCK);
      is(full, "a paste with nothing copied");
      CHECK(!undoSteps, "a step for it");
      shot(dir, "25_page_selected");
      /* copying changes nothing; then the pastes are there */
      press(CPY);
      is(full, "copying");
      CHECK(!undoSteps && brightIn(btn[PST]) > grayPst + 20 && brightIn(btn[LCK]) > grayLck + 20, "PST lit after CPY: %d, %d", brightIn(btn[PST]), brightIn(btn[LCK]));
      /* a left click shows another page, which the buttons are then for */
      page(3);
      CHECK(selected() && shown() == 3 && length() == 64, "page 4: selected %d, page %d", selected(), shown());
      press(PST);
      Buf now = pasted(full, full, 1, 3, NO);
      is(now, "page 2 onto page 4");
      CHECK(undoSteps == 1 && !strcmp(undoName, "Paste Page") && !undoOpen && !dirties && !begins && !rescans, "one undo step: %d, %s", undoSteps, undoName);
      CHECK(!memcmp(made.d, now.d, now.n), "and it holds the paste");
      /* the same copy again, elsewhere */
      page(0);
      press(PST);
      now = pasted(now, full, 1, 0, NO);
      is(now, "page 2 onto page 1 too");
      /* onto itself it is itself */
      page(1);
      press(PST);
      is(now, "page 2 onto itself");
      /* the locks alone: the trigs there stay */
      load(full);
      page(2);
      undoSteps = 0;
      press(LCK);
      now = pasted(full, full, 1, 2, YES);
      is(now, "page 2's locks onto page 3");
      CHECK(undoSteps == 1 && !strcmp(undoName, "Paste Page Locks"), "its step: %d, %s", undoSteps, undoName);
      /* what was copied stays copied when the page changes */
      Buf empty = full;
      memset(empty.d + PAT, 0, 8);
      memset(empty.d + LOCKS, 0xff, UI_STEPS * UI_LOCKS);
      load(empty);
      page(2);
      press(PST);
      is(pasted(empty, full, 1, 2, NO), "the copy of a page since changed");
      /* every page onto every other */
      for (int a = 0; a < 4; ++a)
         for (int b = 0; b < 4; ++b) {
            load(full);
            page(a);
            press(CPY);
            page(b);
            press(PST);
            is(pasted(full, full, a, b, NO), "each page onto each");
         }
      /* an empty page has nothing to copy, with one trig or one lock it has, past the length too */
      load(empty);
      page(0);
      press(CPY);
      page(1);
      press(PST);
      is(pasted(empty, full, 3, 1, NO), "an empty page's CPY replaced the copy");
      for (int one = 0; one < 2; ++one) {
         Buf b = empty;
         if (one) b.d[LOCKS + 31 * UI_LOCKS + 55] = 9; else b.d[PAT + 3] = 0x80;   /* step 32's */
         b.d[PAT + 8] = 20;
         load(b);
         page(1);
         press(CPY);
         load(full);
         page(0);
         press(PST);
         is(pasted(full, b, 1, 0, NO), one ? "one trigless lock past the length" : "one trig past the length");
      }
      /* steps past the length are pasted too, and the length stays */
      {
         Buf b = full;
         b.d[PAT + 8] = 20;
         load(b);
         page(0);
         press(CPY);
         page(1);
         press(PST);
         is(pasted(b, b, 0, 1, NO), "onto a page half past the length");
         CHECK(length() == 20, "LEN %d", length());
      }
      /* a page past the end is not there: a right-click does nothing, a click extends the pattern and shows it */
      {
         Buf b = full;
         b.d[PAT + 8] = 16;
         load(b);
         sel(0);   /* lets go */
         CHECK(!selected(), "a right-click on the selected page lets it go");
         sel(2);
         CHECK(!selected() && shown() == 0 && length() == 16, "a right-click past the end: %d, page %d, LEN %d", selected(), shown(), length());
         sel(0);
         press(CPY);
         sel(3);
         CHECK(selected() && shown() == 0 && length() == 16, "and with a page selected: %d, page %d", selected(), shown());
         page(1);
         CHECK(selected() && shown() == 1 && length() == 32, "a click extends it: page %d, LEN %d", shown(), length());
         b.d[PAT + 8] = 32;
         press(PST);
         is(pasted(b, b, 0, 1, NO), "pasted onto a page just added");
      }
      /* a shorter pattern: the pads are back on page 1, and so are the buttons */
      load(full);
      page(3);
      {
         Buf b = full;
         b.d[PAT + 8] = 10;
         load(b);
         CHECK(shown() == 0 && selected(), "a shorter pattern: page %d", shown());
      }
      /* another page's right-click moves the selection; ctrl-click is a right-click */
      load(full);
      sel(2);
      CHECK(selected() && shown() == 2, "moved to page 3: %d, page %d", selected(), shown());
      sel(2);
      CHECK(!selected() && shown() == 2 && !brightIn(btn[CPY]) && !amber(NSMakeRect(px(2) - 11, 346, 22, 26)), "let go: page %d", shown());
      mouse(NSEventTypeLeftMouseDown, px(1), rowY, NSEventModifierFlagControl, 1);
      mouse(NSEventTypeLeftMouseDragged, px(3), rowY, NSEventModifierFlagControl, 1);
      mouse(NSEventTypeLeftMouseUp, px(3), rowY, NSEventModifierFlagControl, 1);
      pump();
      CHECK(selected() && shown() == 1 && length() == 64, "ctrl-click: %d, page %d", selected(), shown());
      mouse(NSEventTypeLeftMouseDown, px(1), rowY, NSEventModifierFlagControl, 2);   /* no double-click's length */
      mouse(NSEventTypeLeftMouseUp, px(1), rowY, NSEventModifierFlagControl, 2);
      pump();
      CHECK(!selected() && length() == 64, "a ctrl-double-click: LEN %d", length());
      /* not while something is held by the left button */
      mouse(NSEventTypeLeftMouseDown, kx(1, 5), ky(5), 0, 1);
      sel(1);
      CHECK(!selected(), "selected while a knob is held");
      mouse(NSEventTypeLeftMouseUp, kx(1, 5), ky(5), 0, 1);
      /* nor under a setup window */
      click(setupX(0), SETUP_Y);
      sel(1);
      CHECK(!selected(), "selected under a setup window");
      sel(0);
      click(setupX(0), SETUP_Y);
      CHECK([[V valueForKey:@"_setup"] intValue] == -1, "the setup window");
      /* the buttons are redrawn by themselves: when a page is selected, when there is something to copy, and after a press */
      sel(1);
      load(empty);
      page(1);
      ndirty = 0;
      pump();
      click(padx(3), PADY);
      CHECK(redrawn(NSMidX(btn[CPY]), NSMidY(btn[CPY])) && trigs() == 1ull << 19, "the first trig leaves CPY gray");
      pump();
      ndirty = 0;
      press(CPY);
      CHECK(redrawn(NSMidX(btn[CPY]), NSMidY(btn[CPY])), "CPY does not light up when pressed");
      sel(1);
      pump();
      ndirty = 0;
      sel(1);
      CHECK(redrawn(NSMidX(btn[PST]), NSMidY(btn[PST])) && redrawn(px(1), rowY), "selecting the page shown is not drawn");
      /* a trig held by its key while a paste is pressed: letting it go is no tap */
      load(full);
      const uint64_t before = trigs();
      page(1);
      press(CPY);
      page(2);
      key(NSEventTypeKeyDown, 18);
      press(PST);
      key(NSEventTypeKeyUp, 18);
      pump();
      CHECK(trigs() == ((before & ~(0xffffull << 32)) | (before >> 16 & 0xffff) << 32), "the key's release toggled a trig");
      /* the step's own copy is another one */
      load(full);
      page(0);
      right(padx(1), PADY);
      clickButton(1, NO);
      right(padx(1), PADY);
      page(2);
      press(PST);
      is(pasted(full, full, 1, 2, NO), "a step's CPY replaced the page's");
      load(full);
      clickButton(6, YES);
      is(full, "a step's PST with no trig selected");
      /* a press beside the buttons, or on one with the wrong mouse button, pastes nothing */
      load(full);
      undoSteps = 0;
      click(NSMaxX(btn[PST]) + 2, NSMidY(btn[PST]));
      right(NSMidX(btn[PST]), NSMidY(btn[PST]));
      is(full, "beside the buttons");
      /* Esc lets go of latched trigs, then of the page, then closes */
      {
         NSEvent *const escape = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                                characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53];
         BOOL (^esc)(void) = ^BOOL { const BOOL took = ![V performSelector:NSSelectorFromString(@"escape:") withObject:escape]; pump(); return took; };
         hides = 0;
         hideMode = 1;
         right(padx(4), PADY);
         CHECK(selected() && esc() && selected() && ![[V valueForKey:@"_heldLatch"] intValue] && !hides, "Esc lets go of the trigs first");
         CHECK(esc() && !selected() && !hides, "then of the page: %d requests", hides);
         CHECK(esc() && hides == 1, "then closes");
         hides = hideMode = 0;
      }
      /* the pin goes first too, and takes no page meanwhile */
      page(0);
      right(983, 22);
      sel(1);
      CHECK(!selected() && shown() == 0 && [[V valueForKey:@"_pin"] intValue] == -1, "a right-click while a pin hangs: %d", selected());
      /* hidden, it is let go; the copy stays */
      sel(1);
      press(CPY);
      g->hide(P);
      CHECK(!selected(), "selected while hidden");
      g->show(P);
      pump();
      sel(3);
      press(PST);
      is(pasted(full, full, 1, 3, NO), "the copy after hiding");
      g->destroy(P);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "the editor again");
      V = W.contentView.subviews.firstObject;
      load(full);
      CHECK(!selected(), "a new editor has no page selected");
      sel(0);
      press(PST);
      is(pasted(full, full, 1, 0, NO), "the copy in a new editor");
      /* it is not part of the state */
      const Buf a = save();
      press(CPY);
      const Buf b = save();
      CHECK(!memcmp(a.d, b.d, a.n), "a copy is saved");
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);

      /* a new instance has nothing copied; a host without undo is told the state changed */
      P = f->create_plugin(f, &plain, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the pages");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      g = P->get_extension(P, CLAP_EXT_GUI);
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw2 = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw2) && g->show(P), "page gui");
      V = W.contentView.subviews.firstObject;
      load(full);
      sel(0);
      press(PST);
      is(full, "another instance's copy");
      press(CPY);
      right(padx(3), PADY);
      clickButton(3, YES);
      is(full, "the page's CPY enabled a step's PST");
      right(padx(3), PADY);
      page(1);
      dirties = 0;
      press(PST);
      is(pasted(full, full, 0, 1, NO), "in a host without undo");
      CHECK(dirties == 1, "it is told %d times", dirties);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("notes")) {
   /* a step's notes in the editor (4.1 and 4.2, step 1): a tap places a trig on ALL with the last host note (C4 before one), or
    * takes it away; with Shift a NOTE OFF; a host note while steps are held is theirs, and letting go is then no tap; the LED is
    * the unit's colour on ALL (red: all three trigs; green: some; yellow: NOTE OFF) and the note shows on the pad */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the notes");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "notes gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "notes parent/show");
      V = W.contentView.subviews.firstObject;
      flush();
      pump();
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      process(NULL, 0, false);
      MtPattern *q = &ui_of()->pat[0];
      unsigned (^bits)(int) = ^unsigned(int t) {
         static const unsigned bit[UI_MASKS] = {1, 2, 4, 8, 0x40};
         unsigned b = 0;
         for (int m = 0; m < UI_MASKS; ++m) if (atomic_load(&q->mask[m]) >> t & 1) b |= bit[m];
         return b;
      };
      int (^pitch)(int) = ^int(int t) { return atomic_load(&q->pitch[t]); };
      void (^shiftTap)(int) = ^(int i) {
         mouse(NSEventTypeLeftMouseDown, padx(i), PADY, NSEventModifierFlagShift, 1);
         mouse(NSEventTypeLeftMouseUp, padx(i), PADY, NSEventModifierFlagShift, 1);
         pump();
      };
      __block clap_event_note_t n = {{sizeof n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 67, 1.0};
      void (^hostNote)(int) = ^(int key) { n.header.type = CLAP_EVENT_NOTE_ON; n.key = (int16_t)key; process(&n.header, 0, false); pump(); };
      void (^hostOff)(int) = ^(int key) { n.header.type = CLAP_EVENT_NOTE_OFF; n.key = (int16_t)key; process(&n.header, 0, false); pump(); };
      NSRect (^led)(int) = ^NSRect(int i) { return NSMakeRect(padx(i) - 21, 332, 42, 9); };
      int steps0 = undoSteps;
      click(padx(2), PADY);
      CHECK(bits(2) == 0x47 && pitch(2) == 60 && undoSteps == steps0 + 1 && !strcmp(undoName, "Trig"), "a tap: %x, pitch %d, %s", bits(2), pitch(2), undoName);
      const char *(^noteOn)(int) = ^const char *(int pad) {   /* the note drawn on a pad, under its key */
         static char seen[16];
         seen[0] = 0;
         Method m = class_getInstanceMethod(NSString.class, @selector(drawInRect:withAttributes:));
         void (*real)(id, SEL, NSRect, NSDictionary *) = (void *)method_getImplementation(m);
         IMP was = method_setImplementation(m, imp_implementationWithBlock(^(NSString *t, NSRect at, NSDictionary *a) {
            if ([a[NSFontAttributeName] pointSize] == 9 && NSPointInRect(NSMakePoint(padx(pad), 382), at)) snprintf(seen, sizeof seen, "%s", t.UTF8String);
            real(t, @selector(drawInRect:withAttributes:), at, a);
         }));
         rectHash(NSMakeRect(padx(pad) - 24, 324, 48, 84));
         method_setImplementation(m, was);
         return (const char *)seen;
      };
      CHECK(!strcmp(noteOn(2), "C4"), "the step's note: '%s'", noteOn(2));
      click(padx(2), PADY);
      CHECK(bits(2) == 0 && !strcmp(undoName, "Clear Trig"), "a second tap: %x, %s", bits(2), undoName);
      shiftTap(3);
      CHECK(bits(3) == 8 && !strcmp(undoName, "Note Off"), "Shift: NOTE OFF %x, %s", bits(3), undoName);
      shiftTap(3);
      CHECK(bits(3) == 0, "Shift again: %x", bits(3));
      /* the last host note is the next trig's */
      hostNote(67);
      hostOff(67);
      CHECK(!bits(5), "a host note with no step held placed nothing");
      click(padx(5), PADY);
      CHECK(bits(5) == 0x47 && pitch(5) == 67, "a tap after G4: %x, %d", bits(5), pitch(5));
      /* steps held: a latched one, and one held by the mouse, which then is no tap */
      right(padx(6), PADY);
      steps0 = undoSteps;
      hostNote(72);
      CHECK(bits(6) == 0x47 && pitch(6) == 72 && undoSteps == steps0 + 1 && !strcmp(undoName, "Note"), "a held step's note: %x, %d, %s", bits(6), pitch(6), undoName);
      /* keys played while it is down are a chord's; the step shows how many more */
      hostNote(76);
      hostNote(79);
      hostNote(76);   /* again: once */
      hostOff(76); hostOff(79); hostOff(72);
      CHECK(atomic_load(&q->chord[6][0]) == 76 && atomic_load(&q->chord[6][1]) == 79 && atomic_load(&q->chord[6][2]) == UI_NO_PITCH && pitch(6) == 72
            && !strcmp(undoName, "Chord Note"), "a chord: %d %d %d, %s", atomic_load(&q->chord[6][0]), atomic_load(&q->chord[6][1]), atomic_load(&q->chord[6][2]), undoName);
      /* the arrows move a held step's note: a semitone, an octave */
      steps0 = undoSteps;
      NSEvent *(^arrow)(unsigned short) = ^NSEvent *(unsigned short code) {
         return [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                               characters:@" " charactersIgnoringModifiers:@" " isARepeat:NO keyCode:code];
      };
      for (int k = 0; k < 4; ++k) { [V performSelector:NSSelectorFromString(@"escape:") withObject:arrow((unsigned short[]){126, 125, 124, 123}[k])]; pump(); }
      CHECK(pitch(6) == 72 && undoSteps == steps0 + 4, "up, down, right, left: %d, %d steps", pitch(6), undoSteps - steps0);
      [V performSelector:NSSelectorFromString(@"escape:") withObject:arrow(126)];
      [V performSelector:NSSelectorFromString(@"escape:") withObject:arrow(124)];
      pump();
      CHECK(pitch(6) == 85 && !strcmp(noteOn(6), "C#6+2"), "a semitone and an octave up: %d, '%s'", pitch(6), noteOn(6));
      right(padx(6), PADY);
      CHECK([V performSelector:NSSelectorFromString(@"escape:") withObject:arrow(126)] != nil && pitch(6) == 85, "an arrow with no step held is the host's");
      mouse(NSEventTypeLeftMouseDown, padx(9), PADY, 0, 1);
      [V performSelector:NSSelectorFromString(@"escape:") withObject:arrow(126)];
      mouse(NSEventTypeLeftMouseUp, padx(9), PADY, 0, 1);
      pump();
      CHECK(bits(9) == 0 && pitch(9) == 77, "arrows on a step the mouse held: %x, %d", bits(9), pitch(9));   /* the last note, 76, and up */
      mouse(NSEventTypeLeftMouseDown, padx(7), PADY, 0, 1);
      hostNote(74);
      hostOff(74);
      mouse(NSEventTypeLeftMouseUp, padx(7), PADY, 0, 1);
      pump();
      CHECK(bits(7) == 0x47 && pitch(7) == 74, "the mouse's step: %x, %d", bits(7), pitch(7));
      /* the lanes: a cell is one trig of its step, with no pitch coming with it; a NOTE OFF goes; the names and the gaps press nothing */
      CGFloat (^laneY)(int) = ^CGFloat(int k) { return 281 + 14 * k + 6; };
      steps0 = undoSteps;
      click(padx(12), laneY(0));
      CHECK(bits(12) == 1 && pitch(12) == UI_NO_PITCH && !strcmp(undoName, "AMP Trig"), "AMP's lane: %x, %d, %s", bits(12), pitch(12), undoName);
      click(padx(12), laneY(2));
      click(padx(12), laneY(1));
      CHECK(bits(12) == 7 && !strcmp(undoName, "FILT Trig") && undoSteps == steps0 + 3, "all three by the lanes: %x", bits(12));
      click(padx(12), laneY(0));
      CHECK(bits(12) == 6, "AMP off again: %x", bits(12));
      shiftTap(13);
      click(padx(13), laneY(2));
      CHECK(bits(13) == 4, "an LFO trig on a NOTE OFF: %x", bits(13));
      const Buf before = save();
      for (int k = 0; k < 3; ++k) { click(463, laneY(k)); click(padx(3) + 23, laneY(k)); }
      const Buf after = save();
      CHECK(before.n == after.n && !memcmp(before.d, after.d, before.n), "a lane's name or a gap pressed something");
      const uint64_t cellOn = rectHash(NSMakeRect(padx(12) - 21, 295, 42, 13)), cellOff = rectHash(NSMakeRect(padx(14) - 21, 295, 42, 13));   /* FILT's row */
      CHECK(cellOn != cellOff, "a lane's trig is not drawn");
      {   /* on page 2 the lanes are steps 17-32's */
         atomic_store(&q->length, 32);
         atomic_store(&q->mask[UI_AMP], atomic_load(&q->mask[UI_AMP]) | 1ull << 28);
         pump();
         const uint64_t p1 = rectHash(NSMakeRect(padx(12) - 21, 281, 42, 13));
         CGFloat (^pagex)(int) = ^CGFloat(int k) { return 1041 + 24 * k; };   /* as body's SCALE part has them */
         click(pagex(1), SCALEY);
         const uint64_t p2 = rectHash(NSMakeRect(padx(12) - 21, 281, 42, 13));
         click(padx(11), laneY(1));
         CHECK(p1 != p2 && (atomic_load(&q->mask[UI_FILT]) >> 27 & 1), "page 2's lanes");
         click(padx(11), laneY(1));
         click(pagex(0), SCALEY);
      }
      /* the LEDs: the same for two notes on ALL, another for FILT alone, another for NOTE OFF */
      atomic_store(&q->mask[UI_FILT], atomic_load(&q->mask[UI_FILT]) | 1ull << 9);
      shiftTap(10);
      pump();
      const uint64_t red = rectHash(led(5)), green = rectHash(led(9)), yellow = rectHash(led(10)), none = rectHash(led(11));
      CHECK(red == rectHash(led(6)) && red != green && red != yellow && green != yellow && none != red && none != green && none != yellow, "the LEDs' colours");
      shot(dir, "37_notes");
      P->stop_processing(P);
      P->deactivate(P);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("patterns")) {
   /* the editor shows and edits the pattern playing; stopped, BANK and NUMBER change it at once */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the patterns");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "patterns gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "patterns parent/show");
      V = W.contentView.subviews.firstObject;
      flush();
      pump();
      MtUi *ui = ui_of();
      void (^pick)(int) = ^(int k) { setp(P_BANK, k / 16); setp(P_NUMBER, k % 16); };
      int (^asked)(void) = ^int { return (int)(16 * val(P_BANK) + val(P_NUMBER)); };
      const int steps0 = undoSteps;
      click(padx(2), PADY);
      CHECK(ui->cur == 0 && atomic_load(&ui->pat[0].mask[UI_FILT]) == 1 << 2 && undoSteps == steps0 + 1, "a trig in A01");
      ndirty = 0;
      pick(16);
      pump();
      CHECK(ui->cur == 16 && redrawn(padx(2), PADY), "B01 shown, step 3 redrawn");
      click(padx(5), PADY);
      right(padx(5), PADY);
      drag(kx(1, 5), ky(5), -30);
      right(padx(5), PADY);
      CHECK(atomic_load(&ui->pat[16].mask[UI_FILT]) == 1 << 5 && heard(5, P_AMP + 5) > 64 && atomic_load(&ui->pat[0].mask[UI_FILT]) == 1 << 2
            && atomic_load(&ui->pat[0].lock[5][P_AMP + 5]) == -1, "B01's own trig and lock");
      ndirty = 0;
      pick(0);
      pump();
      CHECK(ui->cur == 0 && redrawn(padx(5), PADY) && heard(5, P_AMP + 5) == -1, "A01 again");
      /* both in the state, as version 11 (the taps placed notes); a new instance shows the pattern BANK and NUMBER name */
      Buf b;
      memset(&b, 0, sizeof b);
      clap_ostream_t os = {&b, w};
      pick(17);
      CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->save(P, &os) && b.d[7] == 11 && b.n == 8 + 8 * NPARAM + 4 + 2 * (1 + UI_PAT_BYTES),
            "two patterns saved: version %d, %d bytes", b.d[7], (int)b.n);
      const clap_plugin_t *q = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      clap_istream_t is = {&b, r};
      CHECK(q->init(q) && ((const clap_plugin_state_t *)q->get_extension(q, CLAP_EXT_STATE))->load(q, &is), "load two patterns");
      Buf c;
      memset(&c, 0, sizeof c);
      clap_ostream_t oc = {&c, w};
      CHECK(((const clap_plugin_state_t *)q->get_extension(q, CLAP_EXT_STATE))->save(q, &oc) && c.n == b.n && !memcmp(c.d, b.d, b.n), "the same again");
      q->destroy(q);
      pick(0);
      pump();
      b.pos = 0;
      CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is) && ui->cur == 17 && asked() == 17, "a load shows its pattern: %d", ui->cur);
      pick(16);   /* B02 to B01 by NUMBER; the changes below are BANK's, one event each */
      CHECK(ui->cur == 16, "stopped: B01 at once");
      /* playing: a change waits for the end, which the editor then shows; a stop shows a waiting one at once */
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      double beat = 0;
      for (; beat < 1; beat += 256 / 22050.0) process(NULL, beat, true);
      const clap_event_param_value_t to0 = {{sizeof to0, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, P_BANK, NULL, -1, -1, -1, -1, 0};
      process(&to0.header, beat, true);
      for (beat += 256 / 22050.0; beat < 3.9; beat += 256 / 22050.0) process(NULL, beat, true);
      CHECK(ui->cur == 16, "B01 plays to its end");
      for (; beat < 4.1; beat += 256 / 22050.0) process(NULL, beat, true);
      CHECK(ui->cur == 0, "then A01 plays and is shown: %d", ui->cur);
      const clap_event_param_value_t to16 = {{sizeof to16, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, P_BANK, NULL, -1, -1, -1, -1, 1};
      process(&to16.header, beat, true);
      CHECK(ui->cur == 0, "B01 waits");
      process(NULL, beat, false);
      CHECK(ui->cur == 16, "a stop: B01 at once");
      /* the grid: PATTERN's button opens it on the pattern playing. A click picks one and the grid stays (the user, 2026-12-04);
       * a right-click, a ctrl-click and the arrows move where CPY and PST act, and Return picks that one. */
      int (^setup)(void) = ^int { return [[V valueForKey:@"_setup"] intValue]; };
      int (^cursor)(void) = ^int { return [[V valueForKey:@"_cursor"] intValue]; };
      const uint64_t *has = (const uint64_t *)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_has")));
      CGFloat (^cx)(int) = ^CGFloat(int k) { return 1214 - 484 + 8 + 22 + k % 16 * 28 + 14; };
      CGFloat (^cy)(int) = ^CGFloat(int k) { return 12 + 38 + k / 16 * 22 + 11; };
      const CGFloat cpyX = 1214 - 484 + 32 + 15, pstX = cpyX + 34, bY = 12 + 254 - 30 + 9;
      void (^key)(unsigned short) = ^(unsigned short code) {
         NSEvent *k = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                     characters:@" " charactersIgnoringModifiers:@" " isARepeat:NO keyCode:code];
         [V performSelector:NSSelectorFromString(@"escape:") withObject:k];
         pump();
      };
      click(1288, PATTERN_Y);
      CHECK(setup() == 2 && cursor() == 16, "PATTERN opens the grid on B01: window %d, cursor %d", setup(), cursor());
      CHECK(has[0] == (1ull | 1ull << 16) && !has[1], "A01 and B01 have something: %llx %llx", has[0], has[1]);
      right(cx(36), cy(36));
      CHECK(cursor() == 36 && asked() == 16 && setup() == 2, "a right-click moves the cursor: %d", cursor());
      click(cpyX, bY);
      CHECK(!ui->pat_full, "an empty pattern was copied");
      key(123);
      CHECK(cursor() == 35, "Left: %d", cursor());
      key(126); key(126); key(126);
      CHECK(cursor() == 3, "Up stops at A: %d", cursor());
      key(124); key(125);
      CHECK(cursor() == 20, "Right, Down: %d", cursor());
      right(cx(0), cy(0));
      click(cpyX, bY);
      CHECK(ui->pat_full && asked() == 16, "A01 copied");
      right(cx(36), cy(36));
      const int steps1 = undoSteps;
      click(pstX, bY);
      pump();
      CHECK(atomic_load(&ui->pat[36].mask[UI_FILT]) == 1 << 2 && atomic_load(&ui->pat[36].length) == 16 && undoSteps == steps1 + 1 && !strcmp(undoName, "Paste Pattern"),
            "pasted into C05: %llx, %d steps, %s", (unsigned long long)atomic_load(&ui->pat[36].mask[UI_FILT]), undoSteps - steps1, undoName);
      later(0.3);
      pump();
      CHECK(has[0] == (1ull | 1ull << 16 | 1ull << 36) && !has[1], "C05 marked: %llx", (unsigned long long)has[0]);
      shot(dir, "35_patterns");
      mouse(NSEventTypeLeftMouseDown, cx(40), cy(40), NSEventModifierFlagControl, 1);
      mouse(NSEventTypeLeftMouseUp, cx(40), cy(40), NSEventModifierFlagControl, 1);
      pump();
      CHECK(cursor() == 40 && setup() == 2 && asked() == 16, "a ctrl-click moves the cursor: %d", cursor());
      flush(); begins = ends = values = 0;
      key(36);
      flush();
      CHECK(setup() == 2 && asked() == 40 && ui->cur == 40 && begins == 2 && ends == 2, "Return picks C09: window %d, pattern %d, playing %d, %d %d",
            setup(), asked(), ui->cur, begins, ends);
      flush(); begins = ends = 0;
      click(cx(36), cy(36));
      flush();
      CHECK(setup() == 2 && cursor() == 36 && asked() == 36 && ui->cur == 36 && begins == 1 && ends == 1, "a click picks C05, NUMBER alone: window %d, %d %d, %d gestures",
            setup(), asked(), ui->cur, begins);
      click(cx(36), cy(36));
      flush();
      CHECK(setup() == 2 && begins == 1, "C05 again: nothing set");
      click(cx(0), cy(0));
      flush();
      CHECK(setup() == 2 && cursor() == 0 && asked() == 0 && ui->cur == 0, "a second pick, the grid still open: %d", asked());
      /* PATTERN CHANGE beside them: AT END and NOW, the one in use lit; its name presses nothing; a host's change redraws it */
      const CGFloat endX = 1214 - 106 + 27, nowX = 1214 - 48 + 20, nameX = 1214 - 172 + 40;
      const uint64_t atEnd = rectHash(NSMakeRect(1214 - 106, bY - 9, 98, 18));
      click(nowX, bY);
      flush();
      const uint64_t atNow = rectHash(NSMakeRect(1214 - 106, bY - 9, 98, 18));
      const NSRect endBox = NSMakeRect(1214 - 106 + 4, bY - 7, 46, 14), nowBox = NSMakeRect(1214 - 48 + 4, bY - 7, 32, 14);   /* inside each */
      BOOL (^lit)(NSRect, NSRect) = ^BOOL(NSRect on, NSRect off) {   /* filled: three times as many bright points for its size as the other's text */
         return brightIn(on) * off.size.width > 3 * brightIn(off) * on.size.width;
      };
      CHECK(val(P_PAT_NOW) == 1 && atNow != atEnd && setup() == 2 && lit(nowBox, endBox),
            "NOW: %g, lit %d, %d", val(P_PAT_NOW), brightIn(nowBox), brightIn(endBox));
      click(nameX, bY);
      CHECK(val(P_PAT_NOW) == 1 && setup() == 2, "CHANGE's name pressed something: %g", val(P_PAT_NOW));
      click(endX, bY);
      flush();
      CHECK(val(P_PAT_NOW) == 0 && rectHash(NSMakeRect(1214 - 106, bY - 9, 98, 18)) == atEnd && lit(endBox, nowBox),
            "AT END: %g, lit %d, %d", val(P_PAT_NOW), brightIn(endBox), brightIn(nowBox));
      ndirty = 0;
      setp(P_PAT_NOW, 1);
      pump();
      CHECK(redrawn(nowX, bY) && redrawn(endX, bY) && rectHash(NSMakeRect(1214 - 106, bY - 9, 98, 18)) == atNow, "the host's NOW is drawn");
      setp(P_PAT_NOW, 0);
      pump();
      pick(32);   /* C01: BANK's event below asks for A01 */
      flush();
      key(53);
      CHECK(setup() == -1, "Esc closes the grid");
      click(1288, PATTERN_Y);
      click(1288, PATTERN_Y);
      CHECK(setup() == -1, "PATTERN's button closes it too");
      /* while a change waits, the button says so */
      for (beat = 0; beat < 0.5; beat += 256 / 22050.0) process(NULL, beat, true);
      process(&to0.header, beat, true);
      CHECK(ui->cur == 32 && ui->next == 0, "A01 waits: %d %d", ui->cur, ui->next);
      {
         static char seen[64];
         seen[0] = 0;
         Method m = class_getInstanceMethod(NSString.class, @selector(drawInRect:withAttributes:));
         void (*real)(id, SEL, NSRect, NSDictionary *) = (void *)method_getImplementation(m);
         IMP was = method_setImplementation(m, imp_implementationWithBlock(^(NSString *t, NSRect at, NSDictionary *a) {
            if (NSPointInRect(NSMakePoint(1288, PATTERN_Y), at)) snprintf(seen, sizeof seen, "%s", t.UTF8String);
            real(t, @selector(drawInRect:withAttributes:), at, a);
         }));
         rectHash(NSMakeRect(1224, PATTERN_Y - 29, 128, 44));
         method_setImplementation(m, was);
         CHECK(!strcmp(seen, "C01 → A01"), "PATTERN's button: '%s'", seen);
      }
      shot(dir, "36_waiting");
      process(NULL, beat, false);
      CHECK(ui->cur == 0 && ui->next == 0, "stopped: A01");
      P->stop_processing(P);
      P->deactivate(P);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("titles")) {
   /* every machine's title */
   {
      uint64_t icon[16];
      CHECK(f->get_plugin_count(f) == 23, "twenty-two machines, and SUPER after them");   /* the five after VO-6 have no icon in this editor, which Mono Extra never shows */
      for (int m = 0; m < 16; ++m) {
         P = f->create_plugin(f, &host, f->get_plugin_descriptor(f, (uint32_t)m)->id);
         CHECK(P && P->init(P), "create %d", m);
         PA = P->get_extension(P, CLAP_EXT_PARAMS);
         const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
         CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "gui %d", m);
         W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
         W.releasedWhenClosed = NO;
         clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
         CHECK(g->set_parent(P, &pw) && g->show(P), "parent/show %d", m);
         V = W.contentView.subviews.firstObject;
         const char *name = P->desc->name + strlen("Mono Track ");
         const CGFloat tw = 9.3 * strlen(name), x = 130 - (35 + tw) / 2;   /* the icon, 26 wide, then the name, centred over the panel */
         const NSRect ri = NSMakeRect(x - 1, 17, 28, 18), rn = NSMakeRect(x + 35, 17, tw, 22), rc = NSMakeRect(x + 35 + tw + 9, 19, 16, 15);
         CHECK(brightIn(ri) > 20 && brightIn(rn) > 100 && !amber(NSMakeRect(16, 12, 228, 30)), "%s's title", name);
         icon[m] = rectHash(ri);
         for (int k = 0; k < m; ++k) CHECK(icon[k] != icon[m], "machines %d and %d have the same icon", k, m);
         /* a held step's locks: amber, with their count after the name and inside the panel's width */
         CHECK(!brightIn(rc) && NSMaxX(rc) < 244, "%s: no room for the count", name);
         right(padx(3), PADY);
         drag(kx(0, 7), ky(7), -20);   /* TUNE or INP, which every machine has */
         CHECK(lockv(3, P_SYN + 7) >= 0 && amber(ri) > 10 && amber(rn) > 50 && amber(rc) > 50, "%s: the lock does not show", name);
         if (!strcmp(name, "FX DYNAMIX")) shot(dir, "19_title_lock");
         right(padx(3), PADY);
         CHECK(!amber(NSMakeRect(16, 12, 228, 30)), "%s: amber with no step held", name);
         g->destroy(P);
         [W close];
         P->destroy(P);
      }
   }
   }

   if (part("knobs")) {
   /* a knob turns only on its dial (the user, 2026-12-04, for every knob to come too): on every knob name drawn, in the editor and in each
    * setup window, and on its value line and just above and below its dial, a drag either way and a scroll change nothing; its dial's top
    * and bottom rows turn it */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the knobs");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "knobs gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "knobs parent/show");
      V = W.contentView.subviews.firstObject;
      static NSRect names[64];
      static int nn;
      Method m = class_getInstanceMethod(NSString.class, @selector(drawInRect:withAttributes:));
      void (*real)(id, SEL, NSRect, NSDictionary *) = (void *)method_getImplementation(m);
      IMP was = method_setImplementation(m, imp_implementationWithBlock(^(NSString *t, NSRect at, NSDictionary *a) {
         NSFont *font = a[NSFontAttributeName];
         const double weight = [[font.fontDescriptor objectForKey:NSFontTraitsAttribute][NSFontWeightTrait] doubleValue];
         if (font.pointSize == 11 && [t hasSuffix:@" SETUP"]) nn = 0;   /* a setup window's title: the knobs under it are hidden */
         if (nn < 64 && font.pointSize == 10 && fabs(weight - NSFontWeightSemibold) < 0.01) names[nn++] = at;   /* drawKnob's name */
         real(t, @selector(drawInRect:withAttributes:), at, a);
      }));
      BOOL (^same)(const Buf *) = ^BOOL(const Buf *b) { const Buf now = save(); return now.n == b->n && !memcmp(now.d, b->d, now.n); };
      int probed = 0;
      for (int w = -1; w < 2; ++w) {   /* the editor, then each setup window */
         if (w >= 0) click(setupX(w), SETUP_Y);
         nn = 0;
         rectHash(NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H));
         const int n = nn;
         NSRect seen[64];
         memcpy(seen, names, sizeof seen);
         for (int i = 0; i < n; ++i) {
            const NSRect at = seen[i];
            const CGFloat cx = NSMidX(at), cy = at.origin.y - 5 + 50;   /* the name is drawn 5 below the knob's top, the dial's centre is 50 */
            const CGFloat dead[4] = {NSMidY(at), cy + 37, cy - 23, cy + 23};   /* the name, the value line, just above and below the dial */
            for (int k = 0; k < 4; ++k) {
               const Buf before = save();
               drag(cx, dead[k], -30);
               drag(cx, dead[k], 30);
               scroll(cx, dead[k], 20, 0, 0, NO);
               pump();
               CHECK(same(&before), "%s: a knob at (%.0f, %.0f) turned %.0f from its dial's centre", w < 0 ? "editor" : w ? "KEY" : "VEL", cx, cy, dead[k] - cy);
            }
            for (int k = 0; k < 2; ++k) {   /* the dial's top and bottom rows */
               const Buf before = save();
               drag(cx, cy + (k ? 21.5 : -21.5), -30);
               const Buf up = save();
               drag(cx, cy + (k ? 21.5 : -21.5), 30);
               CHECK(!same(&before) || !same(&up), "%s: the knob at (%.0f, %.0f) did not turn on its dial's %s row", w < 0 ? "editor" : w ? "KEY" : "VEL", cx, cy, k ? "bottom" : "top");
            }
            ++probed;
         }
         if (w >= 0) click(setupX(w), SETUP_Y);
      }
      method_setImplementation(m, was);
      CHECK(probed >= 50, "only %d knobs", probed);
      g->destroy(P);
      [W close];
      P->destroy(P);
   }
   }

   if (part("recording")) {
   /* live recording */
   for (int poly = 0; poly < 2; ++poly) {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create to record");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "rec gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "rec parent/show");
      V = W.contentView.subviews.firstObject;
      MtUi *ui = *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_ui")));
      if (poly) setp(P_POLY, 1);
      natural = poly;   /* recorded the same */
      flush();
      CHECK(P->activate(P, 44100, 1, 512) && P->start_processing(P), "activate");
      enum { BASE = P_FILT, VOL = P_AMP + 5, MULT = P_LFO + 4, SPD = P_LFO + 5 };
      const CGFloat rx = 1153, ex = 1192, ry = 333, bx = kx(2, 0), by = ky(0), vx = kx(1, 5), vy = ky(5);
      const NSEventType DOWN = NSEventTypeLeftMouseDown, DRAG = NSEventTypeLeftMouseDragged, UP = NSEventTypeLeftMouseUp;
      __block int64_t now = -1;
      void (^clocks)(int) = ^(int n) { for (; n > 0; --n) { ++now; process(NULL, (now + 0.3) / 24.0, true); } pump(); };   /* 6 a step */
      void (^stop)(void) = ^{ process(NULL, 0, false); now = -1; };
      BOOL (^armed)(void) = ^BOOL { return atomic_load(&ui->rec); };
      int (^active)(int) = ^int(int id) { return atomic_load(&ui->active[id]); };
      void (^clean)(void) = ^{ undoSteps = undoCancels = begins = ends = values = rescans = dirties = 0; undoName[0] = 0; };
      BOOL (^quiet)(void) = ^BOOL { flush(); return !begins && !ends && !values && !undoSteps && !undoOpen && !undoCancels && !rescans && !dirties; };
      void (^rec)(void) = ^{ click(rx, ry); };
      BOOL (^empty)(void) = ^BOOL { for (int t = 0; t < UI_STEPS; ++t) for (int i = 0; i < UI_LOCKS; ++i) if (heard(t, i) >= 0) return NO; return YES; };
      int (^locksOn)(int) = ^int(int step) { int n = 0; for (int i = 0; i < UI_LOCKS; ++i) n += heard(step, i) >= 0; return n; };
      clean();

      /* off: ERASE does nothing, a knob is the kit's while the host plays */
      mouse(DOWN, ex, ry, 0, 1);
      CHECK(!atomic_load(&ui->erase), "ERASE with REC off");
      mouse(UP, ex, ry, 0, 1);
      clocks(4);
      drag(bx, by, -20);
      flush();
      CHECK(begins == 1 && ends == 1 && values >= 1 && val(BASE) > 10 && empty(), "REC off: %d gestures, BASE %g", begins, val(BASE));
      stop();
      setp(BASE, 20);
      /* armed while stopped: still the kit's; nothing is said to the host */
      clean();
      rec();
      CHECK(armed() && quiet(), "REC armed");
      drag(bx, by, -20);
      flush();
      CHECK(begins == 1 && values >= 1 && val(BASE) > 30 && empty(), "armed, stopped: BASE %g", val(BASE));
      setp(BASE, 20);
      /* playing, a turn locks the nearest step and leaves the parameter */
      clean();
      clocks(2);   /* clock 1 of step 1 */
      CHECK(atomic_load(&ui->rec_step) == 0, "the first half of step 1 records on it, not on %d", atomic_load(&ui->rec_step));
      mouse(DOWN, bx, by, 0, 1);
      CHECK(empty() && quiet() && active(BASE) == -1, "a press alone locks nothing");
      mouse(DRAG, bx, by - 20, 0, 1);   /* 20 x 127 / 200 */
      const int first = heard(0, BASE);
      CHECK(first == 33 && locksOn(0) == 1 && locksOn(1) == 0 && val(BASE) == 20, "turned: %d, %d locks, BASE %g", first, locksOn(0), val(BASE));
      clocks(1);
      CHECK(active(BASE) == first, "it sounds: %d", active(BASE));
      CHECK(quiet(), "the host hears of it: %d %d %d, %d steps", begins, ends, values, undoSteps);
      clocks(1);   /* clock 3: the middle of the step */
      CHECK(atomic_load(&ui->rec_step) == 1 && locksOn(1) == 0, "the second half records on step 2");
      mouse(DRAG, bx, by - 40, 0, 1);
      const int second = heard(1, BASE);
      CHECK(second == 45 && heard(0, BASE) == first && locksOn(2) == 0, "turned on: %d, step 1 %d", second, heard(0, BASE));
      /* held, it locks every step that comes, turned or not */
      clocks(3);
      CHECK(atomic_load(&ui->step) == 1 && heard(1, BASE) == second && locksOn(2) == 0, "step 2 begins");
      clocks(4);
      CHECK(locksOn(2) == 0, "step 3 is locked before it comes");
      clocks(1);   /* the last clock before step 3 */
      CHECK(heard(2, BASE) == second && locksOn(3) == 0, "held, step 3 is not locked: %d", heard(2, BASE));
      clocks(6);
      CHECK(heard(3, BASE) == second && locksOn(4) == 0, "held, step 4: %d", heard(3, BASE));
      /* back to the first value within the lock's own step, and to the same one again: each counts */
      mouse(DRAG, bx, by - 20, 0, 1);
      CHECK(heard(3, BASE) == first, "turned back: %d", heard(3, BASE));
      mouse(UP, bx, by - 20, 0, 1);
      clocks(12);
      CHECK(heard(3, BASE) == first && locksOn(4) == 0 && locksOn(5) == 0 && val(BASE) == 20 && quiet(), "let go, step 5: %d locks", locksOn(4));
      /* pressed, not turned: the steps to come get what sounds; turned up and back, what it had counts as well */
      mouse(DOWN, vx, vy, 0, 1);
      clocks(6);
      const int pressed = atomic_load(&ui->rec_step);
      CHECK(heard(pressed, VOL) == 64 && locksOn((pressed + 1) % 16) == 0, "a knob only pressed: %d", heard(pressed, VOL));
      mouse(DRAG, vx, vy - 20, 0, 1);
      mouse(DRAG, vx, vy, 0, 1);
      CHECK(heard(pressed, VOL) == 64, "up and back: %d", heard(pressed, VOL));
      mouse(UP, vx, vy, 0, 1);
      atomic_store(&ui->pat[ui->cur].lock[pressed][VOL], -1);
      /* a knob starts from what sounds, not from the parameter */
      CHECK(active(BASE) == first, "the lock sounds on: %d", active(BASE));
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 8, 0, 1);
      mouse(UP, bx, by - 8, 0, 1);
      const int at5 = atomic_load(&ui->rec_step);
      CHECK(heard(at5, BASE) == 38, "a turn from what sounds: %d", heard(at5, BASE));
      atomic_store(&ui->pat[ui->cur].lock[at5][BASE], -1);
      /* the pass is one undo step, with all of it in the host's snapshot */
      CHECK(quiet(), "before the pass ends");
      shot(poly ? NULL : dir, "29_recording");
      rec();
      CHECK(!armed() && undoSteps == 1 && !undoOpen && !undoCancels && !dirties && !strcmp(undoName, "Record"), "a pass: %d steps, '%s'", undoSteps, undoName);
      const Saved snap = savedPat(&made);
      CHECK(snap.locks && (int8_t)snap.locks[1 * UI_LOCKS + BASE] == second && (int8_t)snap.locks[3 * UI_LOCKS + BASE] == first && savedv(&made, BASE) == 20, "the snapshot");
      rec();
      rec();
      CHECK(undoSteps == 1, "a pass with nothing in it: %d", undoSteps);
      stop();
      pump();

      /* scrolled, on a trackpad or with a wheel, a knob does in all and looks as it does dragged: held, over old locks, trigs and a note */
      {
         typedef struct { int active, hold, lock[16]; uint64_t look; } Seen;
         enum { TURNED = 40, ALL = 56 };
         static Seen seen[3][ALL];
         static const int move[10] = {4, 0, 4, 0, 0, -4, 0, 8, 0, 0};   /* points of a drag, five times as many of a scroll; a wheel's 10 pixels are a line, which is 8 points */
         clap_event_param_mod_t mod = {{sizeof mod, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_MOD, 0}, VOL, NULL, -1, -1, -1, -1, 9};
         for (int how = 0; how < 3; ++how) {   /* dragged, trackpad, wheel */
            for (int t = 0; t < UI_STEPS; ++t) for (int i = 0; i < UI_LOCKS; ++i) atomic_store(&ui->pat[ui->cur].lock[t][i], -1);
            atomic_store(&ui->pat[ui->cur].lock[3][VOL], 10);
            atomic_store(&ui->pat[ui->cur].lock[5][VOL], 120);
            atomic_store(&ui->pat[ui->cur].lock[8][VOL], 20);
            setTrigs(&ui->pat[ui->cur], 0x114ull);
            setp(VOL, 64);
            clean();
            rec();
            process(&mod.header, 0, false);
            clocks(2);
            CGFloat y = vy;
            if (!how) mouse(DOWN, vx, y, 0, 1);
            for (int k = 0; k < ALL; ++k) {
               const int d = k < TURNED ? move[k % 10] : 0;
               if (!how) { if (d) mouse(DRAG, vx, y -= d, 0, 1); }
               else if (d) {
                  [V setValue:@(now_) forKey:@"_scrollLast"];
                  scroll(vx, vy, how == 2 ? d * 25 / 4 : 5 * d, how == 2 ? 0 : k ? kCGScrollPhaseChanged : kCGScrollPhaseBegan, 0, how == 1);
                  if (how == 2) [V setValue:@(now_ + 60) forKey:@"_scrollUntil"];
               }
               if (k == 11 && how < 2) later(0.4);   /* the fingers rest */
               if (k == TURNED) {   /* let go */
                  if (!how) mouse(UP, vx, y, 0, 1);
                  else if (how == 1) scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
                  else [V setValue:@0 forKey:@"_scrollUntil"];
                  later(0.1);
                  pump();
               }
               clocks(1);
               if (k == 21) {
                  clap_event_note_t n = {{sizeof n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, 1, 0, 0, 60, 1};
                  process(&n.header, (now + 0.6) / 24.0, true);
                  n.header.type = CLAP_EVENT_NOTE_OFF;
                  process(&n.header, (now + 0.6) / 24.0, true);
               }
               pump();
               Seen *s = &seen[how][k];
               memset(s, 0, sizeof *s);
               s->active = active(VOL);
               s->hold = atomic_load(&ui->rec_hold);
               for (int t = 0; t < 16; ++t) s->lock[t] = heard(t, VOL);
               s->look = rectHash(NSMakeRect(vx - 34, vy - 50, 68, 110));
               const Seen *d0 = &seen[0][k];
               int t = 0;
               while (t < 15 && s->lock[t] == d0->lock[t]) ++t;
               CHECK(!memcmp(s, d0, sizeof *s), "%s, clock %d: sounds %d for %d, held %x for %x, step %d %d for %d, %s", how == 1 ? "trackpad" : "wheel", k,
                     s->active, d0->active, s->hold, d0->hold, t + 1, s->lock[t], d0->lock[t], s->look == d0->look ? "looks the same" : "looks different");
               if (how && k == 30) shot(poly || how > 1 ? NULL : dir, "31_scrolled");
            }
            CHECK(seen[how][TURNED - 1].hold >= 0 && seen[how][TURNED].hold == -1 && locksOn(6) == 1 && heard(3, VOL) > 64 && heard(5, VOL) < 120 && heard(8, VOL) == 20 && locksOn(9) == 0,
                  "the sweep: step 4 %d, step 6 %d, step 9 %d", heard(3, VOL), heard(5, VOL), heard(8, VOL));
            CHECK(val(VOL) == 64 && quiet(), "the host hears of it: %d %d", begins, ends);
            rec();
            stop();
         }
         /* taken, it shows its own value, without the modulation, and is redrawn though that is as it was */
         rec();
         clocks(2);
         pump();
         ndirty = 0;
         scroll(vx, vy, 1, kCGScrollPhaseBegan, 0, YES);
         CHECK(redrawn(vx, vy), "a scroll's start is not drawn");
         scroll(vx, vy, -1, kCGScrollPhaseChanged, 0, YES);
         scroll(vx, vy, 125, kCGScrollPhaseChanged, 0, YES);
         scroll(vx, vy, -125, kCGScrollPhaseChanged, 0, YES);
         [V setValue:@64 forKey:@"_scrollValue"];
         pump();
         ndirty = 0;
         scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
         later(0.1);
         pump();
         CHECK(redrawn(vx, vy), "its end is not drawn");
         rec();
         stop();
         mod.amount = 0;
         process(&mod.header, 0, false);
         setTrigs(&ui->pat[ui->cur], 0);
         /* not recording, a scroll is one gesture until a pause, its glide too, as ever */
         clean();
         scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
         scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
         CHECK([[V valueForKey:@"_scrollUntil"] doubleValue] > now_ + 0.06, "a kit scroll ends as it is let go");
         scroll(vx, vy, 20, 0, 1, YES);
         scroll(vx, vy, 0, 0, 3, YES);
         flush();
         CHECK(begins == 1 && !ends, "a kit scroll's glide: %d %d", begins, ends);
         scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
         later(0.4);
         pump();
         flush();
         CHECK(begins == ends && atomic_load(&ui->rec_hold) == -1, "the fingers rest in a kit scroll: %d %d", begins, ends);
         setp(VOL, 64);
      }

      /* how a scroll ends, which lets its knob go */
      for (int t = 0; t < UI_STEPS; ++t) for (int i = 0; i < UI_LOCKS; ++i) atomic_store(&ui->pat[ui->cur].lock[t][i], -1);
      clean();
      rec();
      clocks(13);   /* clock 0 of step 3 */
      int (^hold)(void) = ^int { return atomic_load(&ui->rec_hold); };
      void (^block)(void) = ^{ process(NULL, (now + 0.6) / 24.0, true); };   /* what was recorded sounds */
      void (^wait)(double) = ^(double t) { later(t); pump(); };
      scroll(vx, vy, 100, kCGScrollPhaseBegan, 0, YES);
      scroll(vx, vy, 100, kCGScrollPhaseChanged, 0, YES);
      CHECK(hold() == (VOL << 8 | 89) && heard(2, VOL) == 89, "scrolled: %x, %d", hold(), heard(2, VOL));
      wait(0.4);
      CHECK(hold() == (VOL << 8 | 89), "the fingers rest: %x", hold());
      scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
      wait(0.1);
      CHECK(hold() == -1, "lifted: %x", hold());
      scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
      scroll(vx, vy, 0, kCGScrollPhaseCancelled, 0, YES);
      wait(0.1);
      CHECK(hold() == -1, "cancelled: %x", hold());
      /* it glides on: the same scroll, let go as that ends */
      block();
      scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
      scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
      const double lifted = [[V valueForKey:@"_scrollUntil"] doubleValue], glides = now_;
      scroll(vx, vy, 20, 0, 1, YES);
      CHECK(hold() >> 8 == VOL && lifted < glides + 0.06 && [[V valueForKey:@"_scrollUntil"] doubleValue] >= glides + 0.24, "gliding: %x", hold());
      scroll(vx, vy, 20, 0, 2, YES);
      CHECK(hold() >> 8 == VOL && heard(2, VOL) > 89, "glides on: %x", hold());
      scroll(vx, vy, 0, 0, 3, YES);
      CHECK(hold() == -1, "the glide ends: %x", hold());
      /* a wheel says no more than that it stopped */
      scroll(vx, vy, 10, 0, 0, NO);
      CHECK(hold() >> 8 == VOL, "a wheel: %x", hold());
      wait(0.4);
      CHECK(hold() == -1, "the wheel stopped: %x", hold());
      /* the end never comes, but the pointer moves, or a wheel turns */
      scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
      wait(0.4);
      CHECK(hold() >> 8 == VOL, "the fingers rest at once: %x", hold());
      [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(vx + 1, vy) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
      wait(0.4);
      CHECK(hold() == -1, "the pointer moved on: %x", hold());
      scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
      scroll(vx, vy, 10, 0, 0, NO);
      wait(0.4);
      CHECK(hold() == -1, "a wheel after it: %x", hold());
      /* so small that the value is as it was, it holds the knob, as a press does */
      block();
      const int small = active(VOL);
      scroll(vx, vy, 1, kCGScrollPhaseBegan, 0, YES);
      CHECK(hold() == (VOL << 8 | small), "a small scroll: %x for %x", hold(), VOL << 8 | small);
      /* a press takes a knob from a scroll, whose end does not let go of it; meanwhile nothing scrolls */
      mouse(DOWN, bx, by, 0, 1);
      wait(0.4);
      CHECK(hold() >> 8 == BASE, "pressed: %x", hold());
      const int was = heard(2, VOL);
      scroll(vx, vy, 100, kCGScrollPhaseChanged, 0, YES);
      scroll(bx, by, 100, kCGScrollPhaseChanged, 0, YES);
      CHECK(hold() >> 8 == BASE && heard(2, VOL) == was && heard(2, BASE) == -1, "scrolled while one is pressed: %x, %d", hold(), heard(2, VOL));
      mouse(UP, bx, by, 0, 1);
      CHECK(hold() == -1, "and let go: %x", hold());
      scroll(vx, vy, -100, kCGScrollPhaseChanged, 0, YES);
      CHECK(hold() >> 8 == VOL && heard(2, VOL) < was, "it scrolls again: %x, %d", hold(), heard(2, VOL));
      mouse(DOWN, vx, vy, 0, 2);
      mouse(UP, vx, vy, 0, 2);
      CHECK(hold() == -1 && heard(2, VOL) == 64, "reset under a scroll: %x, %d", hold(), heard(2, VOL));
      /* a scroll right after another goes on from it, though no block has played since */
      block();
      scroll(vx, vy, 100, kCGScrollPhaseBegan, 0, YES);   /* 64 + 12.7 */
      scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
      scroll(vx, vy, 24, kCGScrollPhaseBegan, 0, YES);    /* 77 + 3 */
      CHECK(heard(2, VOL) == 80, "a second scroll at once: %d", heard(2, VOL));
      /* a held step ends it */
      right(padx(9), PADY);
      CHECK(hold() == -1, "a step is held: %x", hold());
      right(padx(9), PADY);
      CHECK(quiet() && val(VOL) == 64, "the host hears of scrolls: %d %d", begins, ends);
      /* a scroll starts from what sounds, and from there counts what it locked last anew */
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      mouse(UP, bx, by - 20, 0, 1);
      CHECK(heard(2, BASE) == 33, "a drag to 33: %d", heard(2, BASE));
      process(NULL, (now + 0.6) / 24.0, true);
      atomic_store(&ui->pat[ui->cur].lock[2][BASE], -1);
      atomic_store(&ui->active[BASE], 30);
      scroll(bx, by, 24, kCGScrollPhaseBegan, 0, YES);
      CHECK(heard(2, BASE) == 33, "a scroll from 30: %d", heard(2, BASE));
      atomic_store(&ui->pat[ui->cur].lock[2][BASE], -1);
      scroll(vx, vy, 0, kCGScrollPhaseEnded, 0, YES);
      /* a move too small to change the value locks nothing */
      mouse(DOWN, vx, vy, 0, 1);
      const int before = heard(2, VOL);
      atomic_store(&ui->pat[ui->cur].lock[2][VOL], -1);
      mouse(DRAG, vx, vy - 0.4, 0, 1);
      mouse(UP, vx, vy - 0.4, 0, 1);
      CHECK(before > 0 && heard(2, VOL) == -1, "a small move: %d", heard(2, VOL));
      /* a double-click elsewhere on the knob: its default */
      mouse(DOWN, vx, vy, 0, 1); mouse(UP, vx, vy, 0, 1);
      mouse(DOWN, vx, vy, 0, 2); mouse(UP, vx, vy, 0, 2);
      pump();
      CHECK(heard(2, VOL) == 64 && val(VOL) == 64 && quiet(), "reset: %d", heard(2, VOL));
      /* typed: the field holds what sounds; a cycle locks MULT as well, where it changes */
      NSTextField *(^field)(void) = ^NSTextField *(void) {
         for (NSView *v in V.subviews) if ([v isKindOfClass:NSTextField.class]) return (NSTextField *)v;
         return nil;
      };
      void (^type)(CGFloat, CGFloat, const char *, const char *) = ^(CGFloat x, CGFloat y, const char *held, const char *t) {
         clocks(1);   /* so what was recorded sounds */
         dbl(x, y);
         CHECK(field() && !strcmp(field().stringValue.UTF8String, held), "the field holds '%s', not '%s'", field() ? field().stringValue.UTF8String : "(none)", held);
         NSTextView *ed = (NSTextView *)field().currentEditor;
         [ed selectAll:nil];
         [ed insertText:[NSString stringWithUTF8String:t] replacementRange:ed.selectedRange];
         [ed doCommandBySelector:@selector(insertNewline:)];
         pump();
         CHECK(!field(), "typed %s", t);
      };
      while (now < 17) clocks(1);
      type(vx, 158 + 87, "64.0", "100");   /* step 4, clock 1 */
      CHECK(heard(3, VOL) == 100 && val(VOL) == 64 && quiet(), "typed: %d, VOL %g", heard(3, VOL), val(VOL));
      type(vx, 158 + 87, "100.0", "7.6");
      CHECK(heard(3, VOL) == 8, "a fraction typed: %d", heard(3, VOL));
      const CGFloat sx = kx(4, 5), sy = 158 + 87;
      while (now < 23) clocks(1);
      type(sx, sy, "64", "1/4");   /* 64 at 8X */
      CHECK(heard(4, SPD) == 64 && heard(4, MULT) == 3 && val(SPD) == 64 && val(MULT) == 0 && quiet(), "a cycle typed: %d %d, %g %g, %d steps", heard(4, SPD), heard(4, MULT), val(SPD), val(MULT), undoSteps);
      type(sx, sy, "64", "32");
      CHECK(heard(4, SPD) == 32 && heard(4, MULT) == 3, "a plain SPD: %d %d", heard(4, SPD), heard(4, MULT));
      atomic_store(&ui->pat[ui->cur].lock[4][MULT], -1);
      type(sx, sy, "32", "1/4");   /* MULT still sounds at 8X, so it needs no lock */
      CHECK(heard(4, SPD) == 64 && heard(4, MULT) == -1, "MULT as it sounds: %d %d", heard(4, SPD), heard(4, MULT));
      /* a list's pick, as a typed value */
      clean();
      dbl(kx(4, 3), 52 + 87);   /* before step 4's middle */
      pickLine(10);
      CHECK(heard(4, P_LFO + 3) == 10 && val(P_LFO + 3) == 0, "WAVE picked while recording: %d, %g", heard(4, P_LFO + 3), val(P_LFO + 3));
      /* what is not lockable stays the host's */
      clean();
      const double level = val(P_LEVEL);
      mouse(DOWN, 1250, 36, 0, 1); mouse(DRAG, 1230, 36, 0, 1); mouse(UP, 1230, 36, 0, 1);
      flush();
      CHECK(begins == 1 && ends == 1 && values >= 1 && val(P_LEVEL) < level, "TRK LV while recording: %d gestures, %g", begins, val(P_LEVEL));
      setp(P_LEVEL, level);

      /* with a step held a knob locks that step, as ever */
      clean();
      right(padx(9), PADY);
      const int was4 = locksOn(4), was5 = locksOn(5);
      drag(bx, by, -20);
      CHECK(heard(9, BASE) == 33 && locksOn(4) == was4 && locksOn(5) == was5 && undoSteps == 1 && !strcmp(undoName, "Lock FILT BASE"), "a held step: %d, %d steps, %s", heard(9, BASE), undoSteps, undoName);
      right(padx(9), PADY);
      /* that step's snapshot had what was recorded, so a pass that ends now is no step of its own */
      rec();
      CHECK(undoSteps == 1 && !armed(), "nothing recorded since: %d", undoSteps);
      rec();
      drag(vx, vy, -20);
      click(padx(12), PADY);   /* a trig in the middle of a pass */
      CHECK(undoSteps == 2 && !strcmp(undoName, "Trig"), "a trig: %d %s", undoSteps, undoName);
      drag(vx, vy, -20);
      rec();
      CHECK(undoSteps == 3 && !strcmp(undoName, "Record"), "and the rest of the pass: %d %s", undoSteps, undoName);
      click(padx(12), PADY);
      stop();

      /* ERASE: each step that comes loses its trig and every lock */
      for (int t = 0; t < 16; ++t) for (int i = 0; i < UI_LOCKS; ++i) atomic_store(&ui->pat[ui->cur].lock[t][i], i % 5 ? -1 : (int8_t)(i % 5 + t % 5));
      setTrigs(&ui->pat[ui->cur], 0xffffull);
      clean();
      rec();
      clocks(2);
      mouse(DOWN, ex, ry, 0, 1);
      pump();
      CHECK(atomic_load(&ui->erase) && locksOn(0) > 0 && trigs() == 0xffff, "ERASE pressed");
      shot(poly ? NULL : dir, "30_erase");
      clocks(3);
      CHECK(trigs() == 0xffff && locksOn(1) > 0, "before step 2 comes");
      clocks(1);
      CHECK(trigs() == 0xfffd && locksOn(1) == 0 && locksOn(0) > 0 && locksOn(2) > 0 && quiet(), "step 2 erased: %llx", trigs());
      clocks(6);
      CHECK(trigs() == 0xfff9 && locksOn(2) == 0, "step 3 erased");
      mouse(UP, ex, ry, 0, 1);
      clocks(6);
      CHECK(!atomic_load(&ui->erase) && trigs() == 0xfff9 && locksOn(3) > 0, "ERASE let go: %llx", trigs());
      rec();
      const Saved m = savedPat(&made);
      CHECK(undoSteps == 1 && !strcmp(undoName, "Record") && m.trig && m.trig[0] == 0xf9 && (int8_t)m.locks[2 * UI_LOCKS] == -1, "an erasing pass: %d", undoSteps);
      /* a step that had only locks counts */
      stop();
      clean();
      setTrigs(&ui->pat[ui->cur], 0);
      atomic_store(&ui->pat[ui->cur].lock[1][3], 5);
      rec();
      clocks(5);
      mouse(DOWN, ex, ry, 0, 1);
      clocks(1);
      mouse(UP, ex, ry, 0, 1);
      rec();
      CHECK(undoSteps == 1 && locksOn(1) == 0 && !trigs(), "a trigless step erased: %d, %d locks", undoSteps, locksOn(1));
      /* and one held over it, no turn, does as well */
      rec();
      clocks(1);
      mouse(DOWN, bx, by, 0, 1);
      clocks(6);
      mouse(UP, bx, by, 0, 1);
      rec();
      CHECK(undoSteps == 2 && locksOn(2) == 1, "a knob held, not turned: %d, %d locks", undoSteps, locksOn(2));
      /* an erased step had nothing: no undo step */
      stop();
      clean();
      for (int t = 0; t < 16; ++t) for (int i = 0; i < UI_LOCKS; ++i) atomic_store(&ui->pat[ui->cur].lock[t][i], -1);
      setTrigs(&ui->pat[ui->cur], 0);
      rec();
      clocks(2);
      mouse(DOWN, ex, ry, 0, 1);
      clocks(12);
      mouse(UP, ex, ry, 0, 1);
      rec();
      CHECK(undoSteps == 0, "nothing to erase");
      stop();

      /* the first step at the start counts too, and the playhead's jumps */
      clean();
      rec();
      clocks(3);
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      CHECK(heard(0, BASE) == 33, "before the jump: %d", heard(0, BASE));
      now = 6 * 8 - 1;
      clocks(1);
      CHECK(heard(8, BASE) == 33 && locksOn(7) == 0 && locksOn(1) == 0, "a jump onto step 9: %d", heard(8, BASE));
      now = 6 * 12 + 1;
      clocks(1);
      CHECK(locksOn(12) == 0 && atomic_load(&ui->rec_step) == 12, "a jump into step 13");
      now = 6 * 13 + 3;
      clocks(1);
      CHECK(locksOn(13) == 0 && atomic_load(&ui->rec_step) == 14, "a jump into the second half of step 14: %d", atomic_load(&ui->rec_step));
      mouse(UP, bx, by - 20, 0, 1);

      /* a note ends locks (NOTE ENDS), but not what is being held */
      now = 6 * 4 + 3;
      for (int t = 0; t < 16; ++t) atomic_store(&ui->pat[ui->cur].lock[t][BASE], -1);
      clocks(1);
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 40, 0, 1);
      clocks(1);
      const int held = active(BASE);
      CHECK(held > 33 && heard(5, BASE) == held && locksOn(4) == 0, "held before step 6: %d", held);
      clap_event_note_t on = {{sizeof on, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, 1, 0, 0, 60, 1};
      process(&on.header, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == held, "a note ended the knob being held: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, (now + 0.6) / 24.0, true);
      mouse(UP, bx, by - 40, 0, 1);
      on.header.type = CLAP_EVENT_NOTE_ON;
      process(&on.header, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == -1, "let go, a note ends it: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, (now + 0.6) / 24.0, true);
      /* and a trig, the same */
      setTrigs(&ui->pat[ui->cur], 0xffffull);
      clocks(2);
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 40, 0, 1);
      clocks(14);
      CHECK(active(BASE) > 33, "held over trigs: %d", active(BASE));
      mouse(UP, bx, by - 40, 0, 1);
      setTrigs(&ui->pat[ui->cur], 0);

      /* what is turned in the second half of a step locks the next one; a note in this one ends it, and a stop before it sounds drops it */
      now = 6 * 10 + 2;
      for (int t = 0; t < 16; ++t) atomic_store(&ui->pat[ui->cur].lock[t][BASE], -1);
      clocks(2);
      on.header.type = CLAP_EVENT_NOTE_ON;
      process(&on.header, (now + 0.6) / 24.0, true);   /* no lock is sounding from before */
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == -1, "a lock from before: %d", active(BASE));
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      mouse(UP, bx, by - 20, 0, 1);
      block();
      CHECK(active(BASE) == 33 && heard(11, BASE) == 33, "turned and let go: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_ON;
      process(&on.header, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == -1, "a note ends what was turned: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, (now + 0.6) / 24.0, true);
      atomic_store(&ui->pat[ui->cur].lock[11][BASE], -1);
      scroll(bx, by, 100, kCGScrollPhaseBegan, 0, YES);
      CHECK(heard(11, BASE) > 20 && heard(10, BASE) == -1, "scrolled in the second half: %d", heard(11, BASE));
      process(NULL, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == heard(11, BASE), "it sounds now: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_ON;
      process(&on.header, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == heard(11, BASE), "a note ended a scroll: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, (now + 0.6) / 24.0, true);
      scroll(bx, by, 0, kCGScrollPhaseEnded, 0, YES);
      wait(0.1);
      on.header.type = CLAP_EVENT_NOTE_ON;
      process(&on.header, (now + 0.6) / 24.0, true);
      CHECK(active(BASE) == -1, "and a note ends it: %d", active(BASE));
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, (now + 0.6) / 24.0, true);
      scroll(bx, by, 100, kCGScrollPhaseChanged, 0, YES);
      stop();
      CHECK(active(BASE) == -1, "turned just before the stop: %d", active(BASE));
      P->on_main_thread(P);
      /* a turn moves the sound as a knob does, a quarter of the way every 8 frames; a step's lock jumps */
      setp(P_AMP + 3, 127);   /* REL */
      setp(P_AMP + 2, 127);
      setp(VOL, 127);
      rec();
      on.header.type = CLAP_EVENT_NOTE_ON;
      process(&on.header, 0.01, true);
      now = 0;
      for (int n = 0; n < 60; ++n) process(NULL, 0.01, true);
      float (^peak)(void) = ^float { float most = 0; for (int i = 0; i < 256; ++i) most = fmaxf(most, fabsf(outL[i])); return most; };
      const float loud = peak();
      for (int n = 0; n < 4; ++n) scroll(vx, vy, -1000, n ? kCGScrollPhaseChanged : kCGScrollPhaseBegan, 0, YES);
      CHECK(heard(0, VOL) == 0 && loud > 0.01, "VOL turned down: %d, at %g", heard(0, VOL), loud);
      process(NULL, 0.01, true);
      process(NULL, 0.01, true);
      const float soon = peak();
      for (int n = 0; n < 120; ++n) process(NULL, 0.01, true);
      CHECK(soon > 0.1 * loud && peak() < 0.02 * loud, "a turn slews: %g, %g, then %g", loud, soon, peak());
      on.header.type = CLAP_EVENT_NOTE_OFF;
      process(&on.header, 0.01, true);
      stop();
      P->on_main_thread(P);
      setp(VOL, 64);
      for (int t = 0; t < 16; ++t) for (int i = 0; i < UI_LOCKS; ++i) atomic_store(&ui->pat[ui->cur].lock[t][i], -1);
      rec();
      clocks(2);

      /* the host's stop ends recording: REC is off, the pass is told on the main thread, the knob is let go */
      mouse(DOWN, vx, vy, 0, 1);
      mouse(DRAG, vx, vy - 20, 0, 1);
      clean();
      callbacks = 0;
      stop();
      CHECK(!armed() && callbacks == 1 && !undoSteps, "stopped: REC %d, %d callbacks, %d steps", armed(), callbacks, undoSteps);
      P->on_main_thread(P);
      CHECK(undoSteps == 1 && !strcmp(undoName, "Record") && !undoOpen, "the pass: %d %s", undoSteps, undoName);
      P->on_main_thread(P);
      CHECK(undoSteps == 1, "once: %d", undoSteps);
      for (int t = 0; t < 16; ++t) atomic_store(&ui->pat[ui->cur].lock[t][VOL], -1);
      for (int n = 0; n < 20; ++n) process(NULL, (n + 0.3) / 24.0, true);   /* the mouse is still down when it plays on, before the editor's next refresh */
      CHECK(active(VOL) == -1, "the knob sounds on after the stop: %d", active(VOL));
      stop();
      CHECK(locksOn(1) == 0 && locksOn(2) == 0 && locksOn(3) == 0, "recorded after the stop");
      const Buf ended = save();
      mouse(DRAG, vx, vy - 60, 0, 1);
      Buf same = save();
      CHECK(!memcmp(&ended, &same, sizeof same), "the drag goes on after the stop");
      mouse(UP, vx, vy - 60, 0, 1);
      flush();
      CHECK(!begins && !ends && !values && atomic_load(&ui->rec_hold) == -1, "the rest of it is the host's: %d %d", begins, values);
      stop();
      P->on_main_thread(P);
      CHECK(callbacks == 1 && undoSteps == 1, "stopped again");
      drag(vx, vy, -20);
      flush();
      CHECK(begins == 1 && ends == 1, "the next one is the host's again");
      setp(VOL, 64);

      /* ERASE down when the host stops erases nothing once it plays on */
      rec();
      clocks(2);
      mouse(DOWN, ex, ry, 0, 1);
      stop();
      setTrigs(&ui->pat[ui->cur], 0xffffull);
      for (int n = 0; n < 20; ++n) process(NULL, (n + 0.3) / 24.0, true);
      CHECK(trigs() == 0xffff, "erased after the stop: %llx", trigs());
      mouse(UP, ex, ry, 0, 1);
      setTrigs(&ui->pat[ui->cur], 0);
      stop();
      P->on_main_thread(P);

      /* a drag begun before the host plays stays the kit's, and so does a scroll */
      clean();
      rec();
      mouse(DOWN, vx, vy, 0, 1);
      mouse(DRAG, vx, vy - 10, 0, 1);
      for (int t = 0; t < 16; ++t) for (int i = 0; i < UI_LOCKS; ++i) atomic_store(&ui->pat[ui->cur].lock[t][i], -1);
      clocks(2);
      mouse(DRAG, vx, vy - 20, 0, 1);
      clocks(8);
      mouse(UP, vx, vy - 20, 0, 1);
      flush();
      CHECK(begins == 1 && ends == 1 && val(VOL) > 70 && empty(), "begun before: %d gestures, VOL %g", begins, val(VOL));
      stop();
      CHECK(!armed(), "stopped with nothing recorded");
      P->on_main_thread(P);
      CHECK(!undoSteps, "and no step: %d", undoSteps);
      rec();
      clean();
      scroll(vx, vy, 20, kCGScrollPhaseBegan, 0, YES);
      scroll(vx, vy, 20, kCGScrollPhaseChanged, 0, YES);
      clocks(2);
      const double before0 = val(VOL);
      scroll(vx, vy, 60, kCGScrollPhaseChanged, 0, YES);
      flush();
      const double kit = val(VOL);
      CHECK(kit > before0 + 7 && empty() && hold() == -1 && begins == 1 && !ends, "a scroll under way when recording began: %g, %d %d", kit, begins, ends);
      scroll(vx, vy, 60, kCGScrollPhaseBegan, 0, YES);
      scroll(vx, vy, 60, kCGScrollPhaseChanged, 0, YES);
      flush();
      CHECK(heard(0, VOL) > 0 && val(VOL) == kit && begins == 1 && ends == 1, "the next one records: %d", heard(0, VOL));
      stop();
      pump();
      CHECK(hold() == -1, "held after the stop: %x", hold());
      const int after = heard(0, VOL);
      scroll(vx, vy, 60, kCGScrollPhaseChanged, 0, YES);
      flush();
      CHECK(val(VOL) == kit && heard(0, VOL) == after && heard(1, VOL) == -1, "a scroll under way when it ended: %g", val(VOL));
      P->on_main_thread(P);

      /* a state loaded under it ends it, with no step: what was recorded is not in that state */
      const Buf old = save();
      rec();
      clocks(2);
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      clean();
      Buf in = old;
      in.pos = 0;
      clap_istream_t is = {&in, r};
      CHECK(((const clap_plugin_state_t *)P->get_extension(P, CLAP_EXT_STATE))->load(P, &is), "load while recording");
      pump();
      clocks(14);
      mouse(UP, bx, by - 20, 0, 1);
      same = save();
      CHECK(!armed() && !undoSteps && !memcmp(old.d + PAT, same.d + PAT, STATE - PAT), "loaded while recording: REC %d, %d steps", armed(), undoSteps);
      rec();
      rec();
      CHECK(!undoSteps, "and nothing is left of it");
      stop();
      P->on_main_thread(P);

      /* hiding the editor ends it, and what was held */
      rec();
      clocks(2);
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      clean();
      g->hide(P);
      CHECK(!armed() && undoSteps == 1 && !strcmp(undoName, "Record") && atomic_load(&ui->rec_hold) == -1, "hidden: REC %d, %d steps", armed(), undoSteps);
      g->show(P);
      rec();
      clocks(2);
      scroll(bx, by, 100, kCGScrollPhaseBegan, 0, YES);
      CHECK(hold() >> 8 == BASE, "scrolled: %x", hold());
      g->hide(P);
      CHECK(!armed() && hold() == -1, "hidden while scrolling: %x", hold());
      g->show(P);
      rec();
      mouse(DOWN, ex, ry, 0, 1);
      CHECK(atomic_load(&ui->erase), "ERASE");
      g->hide(P);
      CHECK(!atomic_load(&ui->erase) && !armed(), "hidden with ERASE down");
      g->show(P);
      pump();

      /* how REC and ERASE look: off, armed, flashing every two steps while it records, ERASE pressed */
      int c[3];
      stop();
      pump();
      pixel(rx - 10, 326, c);
      CHECK(c[0] < 60, "REC off: %d", c[0]);
      pixel(1136.5, ry, c);
      CHECK(c[0] - c[1] < 40, "REC off's edge: %d %d", c[0], c[1]);
      pump(); ndirty = 0;
      rec();
      CHECK(redrawn(rx, ry) && redrawn(ex, ry), "armed redraws");
      pixel(1136.5, ry, c);
      CHECK(c[0] - c[1] > 80, "armed's edge: %d %d", c[0], c[1]);
      pixel(rx - 10, 326, c);
      CHECK(c[0] < 60, "armed is not filled: %d", c[0]);
      for (int step = 0; step < 8; ++step) {
         ndirty = 0;
         clocks(step ? 6 : 1);
         CHECK(redrawn(rx, ry) == !(step & 1), "step %d: REC redrawn %d", step, redrawn(rx, ry));
         pixel(rx - 10, 326, c);   /* it redraws everything */
         CHECK((c[0] > 150) == !(step & 2), "step %d: REC %d", step, c[0]);
      }
      pixel(ex - 10, 326, c);
      CHECK(c[0] < 60, "ERASE not pressed: %d", c[0]);
      pump(); ndirty = 0;
      mouse(DOWN, ex, ry, 0, 1);
      pump();
      CHECK(redrawn(ex, ry), "ERASE redraws");
      pixel(ex - 10, 326, c);
      CHECK(c[0] > 150, "ERASE pressed: %d", c[0]);
      mouse(UP, ex, ry, 0, 1);
      stop();
      P->on_main_thread(P);
      P->stop_processing(P);
      P->deactivate(P);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("keys")) {
   /* the keys of REC, ERASE and CLR LOCKS, and how the focus shows */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.fmstat");
      CHECK(P && P->init(P), "create for the keys");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "keys gui");
      KeyWin *kw = [[KeyWin alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W = kw;
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P) && P->activate(P, 44100, 1, 512) && P->start_processing(P), "keys parent/show");
      V = W.contentView.subviews.firstObject;
      MtUi *ui = *(MtUi **)((char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_ui")));
      enum { A = 0, SS = 1, D = 2, KEY1 = 18, KEY2 = 19 };
      const NSEventType DOWN = NSEventTypeLeftMouseDown, DRAG = NSEventTypeLeftMouseDragged, UP = NSEventTypeLeftMouseUp;
      const NSEventModifierFlags cmd = NSEventModifierFlagCommand, ctrl = NSEventModifierFlagControl, opt = NSEventModifierFlagOption, shift = NSEventModifierFlagShift;
      const CGFloat rx = 1152, ex = 1191.5, ry = 333, cx = 1174, cy = 359, bx = kx(2, 0), by = ky(0), ky0 = 12 + 53 * 6 + 29;
      void (^send)(NSEventType, int, NSEventModifierFlags, BOOL) = ^(NSEventType t, int code, NSEventModifierFlags m, BOOL again) {
         [W sendEvent:[NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:W.windowNumber context:nil   /* an inactive app passes none on */
                                         characters:@"x" charactersIgnoringModifiers:@"x" isARepeat:again keyCode:(unsigned short)code]];
      };
      void (^down)(int) = ^(int code) { send(NSEventTypeKeyDown, code, 0, NO); pump(); };
      void (^up)(int) = ^(int code) { send(NSEventTypeKeyUp, code, 0, NO); pump(); };
      void (^press)(int) = ^(int code) { down(code); up(code); };
      BOOL (^armed)(void) = ^BOOL { return atomic_load(&ui->rec); };
      BOOL (^erasing)(void) = ^BOOL { return atomic_load(&ui->erase); };
      __block int64_t now = -1;
      void (^clocks)(int) = ^(int n) { for (; n > 0; --n) { ++now; process(NULL, (now + 0.3) / 24.0, true); } pump(); };
      void (^clean)(void) = ^{ undoSteps = undoCancels = begins = ends = values = rescans = dirties = 0; undoName[0] = 0; kw.downs = kw.ups = kw.flags = 0; };
      keyed = YES;
      pump();

      /* A is REC, by its place, with Shift too; a repeat is nothing; with Cmd, Ctrl or Option it is the host's */
      clean();
      down(A);
      CHECK(armed() && !kw.downs, "A does not arm");
      send(NSEventTypeKeyDown, A, 0, YES);
      CHECK(armed() && !kw.downs, "a repeat of A");
      up(A);
      CHECK(armed() && !kw.ups, "A let go");
      send(NSEventTypeKeyDown, A, shift, NO);
      CHECK(!armed(), "Shift and A");
      for (int m = 0; m < 3; ++m)
         for (int k = 0; k < 3; ++k) {
            clean();
            send(NSEventTypeKeyDown, k, m == 0 ? cmd : m == 1 ? ctrl : opt, NO);
            CHECK(!armed() && !erasing() && !undoSteps && (!m || kw.downs == 1), "key %d with modifier %d: %d passed on", k, m, kw.downs);
         }
      clean();
      press(49);
      CHECK(kw.downs == 1 && kw.ups == 1 && !armed(), "Space is the host's: %d %d", kw.downs, kw.ups);

      /* S is ERASE while held, with REC on */
      clean();
      down(SS);
      CHECK(!erasing() && !kw.downs, "S with REC off");
      press(A);
      CHECK(armed() && !erasing(), "armed with S held already");
      send(NSEventTypeKeyDown, SS, 0, YES);
      CHECK(!erasing(), "a repeat of S");
      up(SS);
      down(SS);
      CHECK(erasing(), "S does not erase");
      send(NSEventTypeKeyDown, SS, 0, YES);
      CHECK(erasing(), "a repeat of S ends it");
      up(SS);
      CHECK(!erasing() && !kw.ups, "S let go");
      /* the key and the button: both up ends it */
      down(SS); mouse(DOWN, ex, ry, 0, 1); up(SS);
      CHECK(erasing(), "S let go, the button down");
      mouse(UP, ex, ry, 0, 1);
      CHECK(!erasing(), "both up");
      mouse(DOWN, ex, ry, 0, 1); down(SS); mouse(UP, ex, ry, 0, 1);
      CHECK(erasing(), "the button up, S held");
      up(SS);
      CHECK(!erasing(), "both up again");
      down(SS); press(D);
      CHECK(erasing(), "another key's release ends ERASE");
      up(SS);
      mouse(DOWN, ex, ry, 0, 1);
      [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
      CHECK(erasing(), "the button is down, whoever has the keys");
      mouse(UP, ex, ry, 0, 1);
      CHECK(!erasing(), "the button is up");
      down(SS); drag(bx, by, -20); click(700, 200);
      CHECK(erasing(), "another control's release ends ERASE");
      up(SS);
      /* what keeps its release from coming lets it go, and a key held too */
      for (int k = 0; k < 6; ++k) {
         if (!armed()) press(A);
         down(KEY1); down(SS);
         CHECK(erasing() && [[V valueForKey:@"_heldKey"] intValue] == 1, "held, %d", k);
         clean();
         if (k == 0) { send(NSEventTypeFlagsChanged, 55, cmd, NO); CHECK(kw.flags == 1, "Cmd is not passed on"); }
         if (k == 1) [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
         if (k == 2) click(1288, ky0);
         if (k == 3) g->hide(P);
         if (k == 4) [NSNotificationCenter.defaultCenter postNotificationName:NSWindowWillCloseNotification object:W];
         if (k == 5) {
            Method mp = class_getInstanceMethod(NSMenu.class, @selector(popUpMenuPositioningItem:atLocation:inView:));
            __block int state = -1;
            IMP was = method_setImplementation(mp, imp_implementationWithBlock(^BOOL(NSMenu *m, NSMenuItem *it, NSPoint o, NSView *v) { (void)m; (void)it; (void)o; (void)v; state = erasing(); return YES; }));
            click(200, 7);
            method_setImplementation(mp, was);
            CHECK(!state, "ERASE while the menu is open: %d", state);
         }
         CHECK(!erasing() && ![[V valueForKey:@"_heldKey"] intValue], "case %d leaves a key held: ERASE %d, trig %d", k, erasing(), [[V valueForKey:@"_heldKey"] intValue]);
         if (k == 2) click(1288, ky0);
         if (k == 3) {   /* at once, before anything is drawn: S is still down, but was let go */
            g->show(P);
            send(NSEventTypeKeyDown, A, 0, NO);
            mouse(DOWN, ex, ry, 0, 1); mouse(UP, ex, ry, 0, 1);
            CHECK(armed() && !erasing(), "hidden with S down, it erases when shown again");
         }
         pump();
         up(SS); up(KEY1);
         CHECK(!erasing() && !(trigs() & 1), "case %d: its release does something", k);
      }
      for (int k = 0; k < 3; ++k) {   /* other modifiers do not: the release comes with them */
         if (!armed()) press(A);
         down(KEY1); down(SS);
         send(NSEventTypeFlagsChanged, 56, k == 0 ? shift : k == 1 ? ctrl : opt, NO);
         CHECK(erasing() && [[V valueForKey:@"_heldKey"] intValue] == 1, "modifier %d ends the holds", k);
         send(NSEventTypeKeyUp, SS, k == 0 ? shift : k == 1 ? ctrl : opt, NO);
         CHECK(!erasing(), "S let go with modifier %d", k);
         [V setValue:@0 forKey:@"_heldKey"];
      }
      /* REC ends it, and it stays ended when REC comes back with the key down */
      down(SS);
      press(A);
      CHECK(!armed() && !erasing(), "REC off with S down");
      press(A);
      CHECK(armed() && !erasing(), "REC on again with S down");
      mouse(DOWN, ex, ry, 0, 1); mouse(UP, ex, ry, 0, 1);
      CHECK(!erasing(), "S, pressed before REC was on, erases after a click");
      up(SS);
      /* it erases: steps that come while S is down, one undo step */
      press(A);
      CHECK(!armed(), "off");
      for (int t = 0; t < 8; ++t) click(padx(t), PADY);
      CHECK((trigs() & 255) == 255, "trigs to erase");
      now = -1;
      clocks(1);
      press(A);
      clocks(5);
      clean();
      down(SS);
      clocks(12);
      up(SS);
      clocks(12);
      press(A);
      CHECK(undoSteps == 1 && !strcmp(undoName, "Record") && __builtin_popcountll(trigs() & 255) == 6, "erased by key: %llx, %d steps, %s", trigs() & 255, undoSteps, undoName);
      process(NULL, 0, false);
      P->on_main_thread(P);

      /* held longer than a tap, REC is on until it is let go: by its key and by the button, whatever ends the hold */
      void (^held)(void) = ^{ later(0.27); pump(); };
      for (int by = 0; by < 2; ++by) {
         void (^pressRec)(void) = ^{ if (by) mouse(DOWN, rx, ry, 0, 1); else send(NSEventTypeKeyDown, A, 0, NO); pump(); };
         void (^letGo)(void) = ^{ if (by) mouse(UP, rx, ry, 0, 1); else send(NSEventTypeKeyUp, A, 0, NO); pump(); };
         pressRec(); letGo();
         CHECK(armed(), "a tap leaves it on, %d", by);
         held();
         CHECK(armed(), "a tap ends by itself, %d", by);
         pressRec();
         CHECK(!armed(), "a press turns it off, %d", by);
         held(); letGo();
         CHECK(!armed(), "a long press that turned it off, %d", by);
         pressRec(); held();
         CHECK(armed(), "held, %d", by);
         if (!by) { send(NSEventTypeKeyDown, A, 0, YES); CHECK(armed(), "a repeat while held"); }
         letGo();
         CHECK(!armed(), "let go after a hold, %d", by);
         letGo();
         CHECK(!armed(), "let go again, %d", by);
         /* the other one's release is not its own */
         pressRec(); held();
         if (by) send(NSEventTypeKeyUp, A, 0, NO); else { mouse(DOWN, 700, 275, 0, 1); mouse(UP, 700, 275, 0, 1); }
         CHECK(armed(), "another release ends it, %d", by);
         letGo();
         CHECK(!armed(), "its own, %d", by);
         /* turned off and on again by the other while it is held: it is the other's now */
         pressRec(); held();
         if (by) press(A); else { mouse(DOWN, rx, ry, 0, 1); mouse(UP, rx, ry, 0, 1); pump(); }
         CHECK(!armed(), "turned off while held, %d", by);
         if (by) { send(NSEventTypeKeyDown, A, 0, NO); send(NSEventTypeKeyUp, A, 0, NO); } else { mouse(DOWN, rx, ry, 0, 1); mouse(UP, rx, ry, 0, 1); }
         CHECK(armed(), "turned on again, %d", by);
         held(); letGo();
         CHECK(armed(), "the first one's release ends what the other began, %d", by);
         pressRec(); letGo();
         CHECK(!armed(), "off, %d", by);
      }
      /* whatever keeps the key's release from coming lets it go: after a hold it is off, after a tap it stays on */
      for (int k = 0; k < 5; ++k)
         for (int tapped = 0; tapped < 2; ++tapped) {
            down(A);
            if (!tapped) held();
            if (k == 0) send(NSEventTypeFlagsChanged, 55, cmd, NO);
            if (k == 1) [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
            if (k == 2) click(1288, ky0);
            if (k == 3) g->hide(P);
            if (k == 4) {
               Method mp = class_getInstanceMethod(NSMenu.class, @selector(popUpMenuPositioningItem:atLocation:inView:));
               IMP was = method_setImplementation(mp, imp_implementationWithBlock(^BOOL(NSMenu *m, NSMenuItem *it, NSPoint o, NSView *v) { (void)m; (void)it; (void)o; (void)v; return YES; }));
               click(200, 7);
               method_setImplementation(mp, was);
            }
            CHECK(armed() == (tapped && k != 3), "case %d, %s: REC is %d", k, tapped ? "a tap" : "held", armed());
            if (k == 2) click(1288, ky0);
            if (k == 3) g->show(P);
            held();
            up(A);
            CHECK(armed() == (tapped && k != 3), "case %d, %s: its release, later, makes REC %d", k, tapped ? "a tap" : "held", armed());
            if (armed()) press(A);
         }
      /* the host's stop ends it, and the release then does nothing to a REC turned on meanwhile */
      process(NULL, 0.01, true);
      down(A); held();
      process(NULL, 0, false);
      pump();
      P->on_main_thread(P);
      CHECK(!armed(), "the host's stop");
      mouse(DOWN, rx, ry, 0, 1); mouse(UP, rx, ry, 0, 1);
      up(A);
      CHECK(armed(), "the key let go after the host's stop");
      press(A);
      /* the button is down, whoever has the keys */
      mouse(DOWN, rx, ry, 0, 1); held();
      [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
      CHECK(armed(), "the focus lost with the button down");
      mouse(UP, rx, ry, 0, 1);
      CHECK(!armed(), "the button let go");
      /* the mouse let go while a pin is loose */
      mouse(DOWN, rx, ry, 0, 1); held();
      right(983, 22);
      CHECK([[V valueForKey:@"_pin"] intValue] == 0, "a pin with REC held");
      mouse(UP, rx, ry, 0, 1);
      CHECK(!armed(), "let go with a pin loose");
      right(983, 22);
      press(A);
      mouse(DOWN, ex, ry, 0, 1); right(983, 22); mouse(UP, ex, ry, 0, 1);
      CHECK(!erasing() && armed(), "ERASE let go with a pin loose");
      right(983, 22);
      press(A);
      /* a hold: what is turned while it lasts is recorded, as one undo step, and the knob is the kit's again after it */
      now = -1;
      clocks(1);
      clean();
      down(A); held();
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      const int was = heard(0, P_FILT);
      CHECK(was >= 0 && !undoSteps, "recorded while held: %d", was);
      up(A);
      CHECK(!armed() && undoSteps == 1 && !strcmp(undoName, "Record"), "let go: %d steps, %s", undoSteps, undoName);
      const double kit = val(P_FILT);
      mouse(DRAG, bx, by - 40, 0, 1);
      clocks(12);
      CHECK(heard(0, P_FILT) == was && val(P_FILT) == kit, "the drag went on after it");
      mouse(UP, bx, by - 40, 0, 1);
      drag(bx, by, -10);
      flush();
      CHECK(val(P_FILT) != kit && heard(0, P_FILT) == was, "the kit's again");
      /* with ERASE: letting REC go ends that too */
      down(A); held(); down(SS);
      CHECK(erasing(), "held both");
      up(A);
      CHECK(!armed() && !erasing(), "A let go first");
      up(SS);
      process(NULL, 0, false);
      P->on_main_thread(P);
      right(padx(0), PADY); press(D); right(padx(0), PADY);
      setp(P_FILT, 0);
      flush();

      /* D is CLR LOCKS: of the steps held by key, mouse or latch; one named step, and the held keys were no taps */
      for (int how = 0; how < 3; ++how)
         for (int button = 0; button < 2; ++button) {
            if (how == 1 && button) continue;   /* one mouse */
            right(padx(3), PADY); drag(bx, by, -20); right(padx(3), PADY);
            right(padx(5), PADY); drag(bx, by, -20); right(padx(5), PADY);
            CHECK(lockv(3, P_FILT) >= 0 && lockv(5, P_FILT) >= 0, "locks to clear");
            const uint64_t t0 = trigs();
            clean();
            if (button) click(cx, cy); else press(D);
            CHECK(!undoSteps && lockv(3, P_FILT) >= 0, "nothing held: %d steps", undoSteps);
            if (how == 0) down(21); else if (how == 1) mouse(DOWN, padx(3), PADY, 0, 1); else right(padx(3), PADY);
            clean();
            if (button) click(cx, cy); else press(D);
            CHECK(undoSteps == 1 && !strcmp(undoName, "Clear Locks") && lockv(3, P_FILT) == -1 && lockv(5, P_FILT) >= 0, "held %d, button %d: %d steps, %s", how, button, undoSteps, undoName);
            clean();
            if (button) click(cx, cy); else { press(D); send(NSEventTypeKeyDown, D, 0, YES); }
            CHECK(!undoSteps, "nothing left to clear is %d steps", undoSteps);
            if (how == 0) up(21); else if (how == 1) mouse(UP, padx(3), PADY, 0, 1); else right(padx(3), PADY);
            CHECK(trigs() == t0 && !undoSteps, "letting go was a tap: %llx, %llx", trigs(), t0);
            down(21);   /* a held step with nothing to clear is no tap either */
            if (button) click(cx, cy); else press(D);
            up(21);
            CHECK(trigs() == t0 && !undoSteps, "a step with no locks: a tap");
         }
      /* in the middle of a lock's drag: the drag goes on and writes it again, all one undo step */
      down(21);
      clean();
      mouse(DOWN, bx, by, 0, 1);
      mouse(DRAG, bx, by - 20, 0, 1);
      CHECK(lockv(3, P_FILT) >= 0, "dragged");
      press(D);
      CHECK(lockv(3, P_FILT) == -1 && !undoSteps, "cleared under the drag: %d steps", undoSteps);
      mouse(DRAG, bx, by - 40, 0, 1);
      CHECK(lockv(3, P_FILT) >= 0, "the drag goes on");
      mouse(UP, bx, by - 40, 0, 1);
      up(21);
      pump();
      CHECK(undoSteps == 1 && !undoOpen, "%d steps", undoSteps);

      /* off, or with a pin on its way, or a value being typed, they are not these keys */
      click(1288, ky0);
      clean();
      press(A); press(D);
      CHECK(!armed() && kw.downs == 2 && kw.ups == 2, "with capture off: %d %d passed on", kw.downs, kw.ups);
      for (int k = 0; k < 2; ++k) {   /* even if it is given them */
         NSEvent *e = [NSEvent keyEventWithType:k ? NSEventTypeKeyUp : NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                     characters:@"x" charactersIgnoringModifiers:@"x" isARepeat:NO keyCode:A];
         if (k) [V keyUp:e]; else [V keyDown:e];
      }
      CHECK(!armed() && kw.downs == 3 && kw.ups == 3, "with capture off, given the keys");
      click(1288, ky0);
      right(983, 22);
      CHECK([[V valueForKey:@"_pin"] intValue] == 0, "a pin");
      clean();
      press(A); press(SS); down(21);
      CHECK(!armed() && !erasing() && [[V valueForKey:@"_pin"] intValue] >= -1, "keys while a pin is on its way");
      up(21);
      while ([[V valueForKey:@"_pin"] intValue] >= 0) right(983, 22);
      dbl(kx(1, 6), ky(6) + 37);
      CHECK([W.firstResponder isKindOfClass:NSTextView.class], "a value is typed");
      clean();
      press(A); press(D);
      CHECK(!armed() && !undoSteps, "typed letters are keys");
      [V performSelector:NSSelectorFromString(@"closeField:") withObject:nil];
      pump();

      /* the focus: a frame while the window has the keys, capture on or off */
      int c[3];
      const NSPoint edges[4] = {{0, 200}, {MT_GUI_W - 1, 200}, {700, 0}, {700, MT_GUI_H - 1}};
      int (^edge)(NSPoint) = ^int(NSPoint p) {   /* the point right and below of p */
         const NSRect r = NSMakeRect(p.x, p.y, 1, 1);
         [V setNeedsDisplay:YES];
         NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
         [V cacheDisplayInRect:r toBitmapImageRep:rep];
         return rep.bitmapData[(rep.pixelsHigh / 2) * rep.bytesPerRow + (rep.pixelsWide / 2) * rep.bitsPerPixel / 8];
      };
      const NSRect capture = NSMakeRect(1224, 12 + 53 * 6 + 17, 128, 24);
      for (int k = 0; k < 8; ++k) {
         const BOOL key = k & 1, on = (k & 2) != 0, typing = (k & 4) != 0;
         if (typing && !key) continue;
         keyed = key;
         if ([[V valueForKey:@"_keys"] boolValue] != on) click(1288, ky0);
         if (typing) dbl(kx(1, 6), ky(6) + 37);
         pump();
         for (int e = 0; e < 4; ++e) {
            const int lit = edge(edges[e]);
            CHECK((lit > 80) == key, "key %d, capture %d: edge %d is %d", key, on, e, lit);
         }
         pixel(NSMidX(capture) - 40, NSMidY(capture), c);
         CHECK((c[0] > 150) == (key && on) && (on || c[0] < 40) && (!on || c[0] > 60), "key %d, capture %d: ON is %d", key, on, c[0]);   /* on, it is never as dark as off */
         const int letter = brightIn(NSMakeRect(padx(0) - 8, PADY - 8, 16, 16));
         CHECK((letter > 10) == (key && on), "key %d, capture %d: the trig's letter %d", key, on, letter);
         for (int b = 0; b < 2; ++b) {   /* A's and D's: no brighter than the buttons' names, but brighter than without */
            int px = 0;
            const NSRect at0 = b ? NSMakeRect(1200, 352, 8, 14) : NSMakeRect(1158, 327, 8, 12);
            [V setNeedsDisplay:YES];
            NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:at0];
            [V cacheDisplayInRect:at0 toBitmapImageRep:rep];
            for (NSInteger y = 0; y < rep.pixelsHigh; ++y) for (NSInteger x = 0; x < rep.pixelsWide; ++x) px = MAX(px, (rep.bitmapData + y * rep.bytesPerRow + x * rep.bitsPerPixel / 8)[1]);
            CHECK((px > 100) == (key && on) && px > 35, "key %d, capture %d: the letter on %s is %d", key, on, b ? "CLR LOCKS" : "REC", px);
         }
         if (!typing) shot(dir, key ? on ? "24_focus" : "24_focus_capture_off" : on ? "24_no_focus" : "24_no_focus_capture_off");
         if (typing) [V performSelector:NSSelectorFromString(@"closeField:") withObject:nil];
         pump();
      }
      /* it follows the focus by itself, and redraws once */
      if (![[V valueForKey:@"_keys"] boolValue]) click(1288, ky0);
      __block int redraws = 0;
      Method md = class_getInstanceMethod(V.class, @selector(setNeedsDisplay:));
      void (*real)(id, SEL, BOOL) = (void *)method_getImplementation(md);
      class_replaceMethod(V.class, @selector(setNeedsDisplay:), imp_implementationWithBlock(^(id v, BOOL on) { redraws += on && v == V; real(v, @selector(setNeedsDisplay:), on); }), "v@:B");
      for (int k = 0; k < 3; ++k) {
         keyed = k & 1;
         redraws = 0;
         pump(); pump(); pump();
         CHECK(redraws == 1, "focus %d: redrawn %d times", keyed, redraws);
         redraws = 0;
         pump();
         CHECK(!redraws, "redrawn with the focus as it was");
      }
      class_replaceMethod(V.class, @selector(setNeedsDisplay:), (IMP)real, "v@:B");
      /* another view of the window has the keys: the letters are dim, Esc is still the editor's */
      keyed = YES;
      [W makeFirstResponder:nil];
      pump();
      CHECK(edge(edges[0]) > 80, "the frame: %d", edge(edges[0]));
      pixel(NSMidX(capture) - 40, NSMidY(capture), c);
      CHECK(c[0] > 60 && c[0] < 150, "ON with the keys elsewhere: %d", c[0]);
      keyed = NO;
      P->stop_processing(P);
      P->deactivate(P);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("no undo")) {
   /* a host without undo is told the state changed, once, when the pass ends */
   {
      P = f->create_plugin(f, &plain, "works.reconstruction.monoextra.phaser");
      CHECK(P && P->init(P), "create to record");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "rec gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P) && P->activate(P, 44100, 1, 512) && P->start_processing(P), "rec parent/show");
      V = W.contentView.subviews.firstObject;
      click(1153, 333);
      process(NULL, 0.01, true);
      dirties = undoSteps = 0;
      drag(kx(2, 0), ky(0), -20);
      drag(kx(0, 0), ky(0), -20);
      CHECK(!dirties && heard(0, P_FILT) >= 0 && heard(0, P_SYN) >= 0, "an effect's knobs: %d %d", heard(0, P_FILT), heard(0, P_SYN));
      click(1153, 333);
      CHECK(dirties == 1 && !undoSteps, "a host without undo: %d", dirties);
      P->stop_processing(P);
      P->deactivate(P);
      g->destroy(P);
      V = nil;
      [W close];
      P->destroy(P);
   }
   }

   if (part("Esc")) {
   /* Esc, through the application as AppKit sends it */
   {
      P = f->create_plugin(f, &host, "works.reconstruction.monoextra.ens");
      CHECK(P && P->init(P), "create ENS");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_plugin_gui_t *g = P->get_extension(P, CLAP_EXT_GUI);
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false), "ENS gui");
      W = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -6000, MT_GUI_W, MT_GUI_H) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      W.releasedWhenClosed = NO;
      NSWindow *other = [[NSWindow alloc] initWithContentRect:NSMakeRect(-6000, -5000, 200, 100) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
      other.releasedWhenClosed = NO;
      clap_window_t pw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
      CHECK(g->set_parent(P, &pw) && g->show(P), "ENS parent/show");
      V = W.contentView.subviews.firstObject;
      void (^press)(NSWindow *, unsigned short, NSEventModifierFlags, BOOL) = ^(NSWindow *win, unsigned short code, NSEventModifierFlags mods, BOOL repeat) {
         [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:mods timestamp:0 windowNumber:win.windowNumber context:nil
                                         characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:repeat keyCode:code]];
         spin();
      };
      void (^esc)(void) = ^{ press(W, 53, 0, NO); };
      NSEvent *const e = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil
                                        characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:53];
      int (^setup)(void) = ^int { return [[V valueForKey:@"_setup"] intValue]; };
      {   /* the ratio is part of an interval, so its field has it */
         setp(P_SYN + 1, 104);
         pump();
         dbl(kx(0, 1), 52 + 87);
         NSTextField *fd = nil;
         for (NSView *v in V.subviews) if ([v isKindOfClass:NSTextField.class]) fd = (NSTextField *)v;
         CHECK(fd && !strcmp(fd.stringValue.UTF8String, "+7.02 st (3/2)"), "PCH3's field: %s", fd ? fd.stringValue.UTF8String : "none");
         [(NSTextView *)fd.currentEditor doCommandBySelector:@selector(cancelOperation:)];
         pump();
      }
      hideMode = 1;
      esc();
      CHECK(hides == 1, "Esc: %d requests", hides);
      press(W, 53, 0, YES);
      press(W, 53, NSEventModifierFlagShift, NO);
      press(W, 53, NSEventModifierFlagCommand, NO);
      press(W, 49, 0, NO);
      press(other, 53, 0, NO);
      CHECK(hides == 1, "a repeat, Shift, Cmd, Space or another window's Esc closes: %d", hides);
      /* with KEYBOARD CAPTURE off too */
      click(1288, 12 + 53 * 6 + 22);
      CHECK(W.firstResponder != V, "capture off");
      esc();
      CHECK(hides == 2, "Esc with capture off");
      /* a setup window first, then the editor */
      click(setupX(0), SETUP_Y);
      CHECK(setup() == 0, "VEL SETUP");
      esc();
      CHECK(setup() == -1 && hides == 2, "Esc on a setup window: setup %d, %d requests", setup(), hides);
      click(setupX(1), SETUP_Y);
      press(W, 53, 0, YES);
      CHECK(setup() == 1 && hides == 2, "a repeat closed the setup window");
      esc();
      esc();
      CHECK(setup() == -1 && hides == 3, "the second Esc");
      /* every latched trig is let go before the editor closes, after a setup window and a typed value */
      unsigned (^latched)(void) = ^unsigned { return [[V valueForKey:@"_heldLatch"] unsignedIntValue]; };
      const uint64_t before = trigs();
      right(padx(3), PADY);
      right(padx(5), PADY);
      CHECK(latched() == 0x28, "two latched: %x", latched());
      press(W, 53, 0, YES);
      press(W, 53, NSEventModifierFlagShift, NO);
      press(other, 53, 0, NO);
      CHECK(latched() == 0x28, "a repeat, Shift or another window's Esc let go: %x", latched());
      click(setupX(0), SETUP_Y);
      esc();
      CHECK(setup() == -1 && latched() == 0x28 && hides == 3, "the setup window goes first: %x", latched());
      dbl(kx(0, 6), ky(6) + 37);
      CHECK(V.subviews.count == 1, "a lock's field");
      esc();
      [W.firstResponder keyDown:e];
      CHECK(!V.subviews.count && latched() == 0x28 && hides == 3, "Esc in a field let go: %x", latched());
      esc();
      CHECK(!latched() && hides == 3 && trigs() == before, "Esc on latched trigs: %x, %d requests", latched(), hides);
      pump();
      CHECK(!amber(NSMakeRect(16, 12, 228, 30)), "a step still shows as held");
      right(padx(3), PADY);
      CHECK(![V performSelector:NSSelectorFromString(@"escape:") withObject:e] && !latched(), "the Esc that let go is passed on");
      /* a lock being dragged ends there: the rest of the drag moves neither the lock nor the kit value */
      right(padx(3), PADY);
      const double tune = val(P_SYN + 7);
      const int steps = undoSteps;
      mouse(NSEventTypeLeftMouseDown, kx(0, 7), ky(7), 0, 1);
      mouse(NSEventTypeLeftMouseDragged, kx(0, 7), ky(7) - 20, 0, 1);
      const int lock = lockv(3, P_SYN + 7);
      CHECK(lock >= 0 && undoOpen == 1, "a lock drag: %d", lock);
      esc();
      mouse(NSEventTypeLeftMouseDragged, kx(0, 7), ky(7) - 60, 0, 1);
      CHECK(!undoOpen && undoSteps == steps + 1, "the drag's undo step: %d open, %d steps", undoOpen, undoSteps - steps);
      mouse(NSEventTypeLeftMouseUp, kx(0, 7), ky(7) - 60, 0, 1);
      pump();
      CHECK(!latched() && lockv(3, P_SYN + 7) == lock && val(P_SYN + 7) == tune && hides == 3, "Esc in a lock drag: lock %d, value %g", lockv(3, P_SYN + 7), val(P_SYN + 7));
      /* a value being typed first, even over a setup window */
      click(setupX(0), SETUP_Y);
      const double add = val(P_ASSIGN + 2);
      dbl(1214 - 178 + 8 + 54 * 2 + 27, 12 + 42 + 87);
      CHECK(V.subviews.count == 1, "a field");
      [((NSTextField *)V.subviews.firstObject).currentEditor insertText:@"20"];
      esc();
      CHECK(V.subviews.count == 1 && setup() == 0 && hides == 3, "the field's Esc was taken");
      [W.firstResponder keyDown:e];   /* a background app has no key window, so AppKit stops there */
      CHECK(!V.subviews.count && val(P_ASSIGN + 2) == add && setup() == 0 && hides == 3, "Esc in a field: %lu fields, setup %d, %d requests", (unsigned long)V.subviews.count, setup(), hides);
      esc();
      CHECK(setup() == -1 && hides == 3, "Esc after the field");
      /* the host refuses: it gets the key; hidden: no Esc is taken */
      hideMode = 0;
      CHECK([V performSelector:NSSelectorFromString(@"escape:") withObject:e] == e && hides == 4, "a refused Esc is not passed on");
      hideMode = 1;
      CHECK(![V performSelector:NSSelectorFromString(@"escape:") withObject:e] && hides == 5, "an accepted Esc is passed on");
      g->hide(P);
      esc();
      CHECK(hides == 5, "Esc while hidden");
      g->show(P);
      esc();
      CHECK(hides == 6, "Esc after showing again");
      /* a host that hides, then one that destroys, before request_hide returns */
      hideMode = 2;
      esc();
      esc();
      CHECK(hides == 7 && V.hidden, "hidden inside the request");
      g->show(P);
      esc();
      CHECK(hides == 8 && V.hidden, "hidden again");
      g->destroy(P);
      V = nil;
      hideMode = 3;
      __weak NSView *gone = nil;
      @autoreleasepool {   /* a fresh editor, so nothing of this test still holds it */
         CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "a fresh editor");
         gone = W.contentView.subviews.firstObject;
         esc();
      }
      CHECK(hides == 9 && !gone && !W.contentView.subviews.count, "destroyed inside the request: %d requests, %s, %lu subviews", hides, gone ? "alive" : "gone", (unsigned long)W.contentView.subviews.count);
      esc();
      CHECK(hides == 9, "Esc after the editor is gone");
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "reopen");
      /* another host is asked, even when its window could be closed */
      CloseCounter *counter = [CloseCounter new];
      W.delegate = counter;
      W.styleMask |= NSWindowStyleMaskClosable;
      hideMode = 1;
      esc();
      CHECK(hides == 10 && !counter.asked, "another host's window: %d requests, asked %d", hides, counter.asked);
      W.styleMask &= ~NSWindowStyleMaskClosable;
      g->destroy(P);
      P->destroy(P);

      /* in Bitwig: the window's own close button, if it has one */
      P = f->create_plugin(f, &bitwig, "works.reconstruction.monoextra.chorus");
      CHECK(P && P->init(P), "create CHORUS in Bitwig");
      PA = P->get_extension(P, CLAP_EXT_PARAMS);
      g = P->get_extension(P, CLAP_EXT_GUI);
      hides = 0;
      CHECK(g->create(P, CLAP_WINDOW_API_COCOA, false) && g->set_parent(P, &pw) && g->show(P), "CHORUS gui");
      esc();
      CHECK(hides == 1 && !counter.asked, "no close button: %d requests, asked %d", hides, counter.asked);
      W.styleMask |= NSWindowStyleMaskClosable;
      V = W.contentView.subviews.firstObject;
      click(setupX(0), SETUP_Y);
      esc();
      CHECK([[V valueForKey:@"_setup"] intValue] == -1 && !counter.asked, "Esc on a setup window in Bitwig");
      press(W, 53, 0, YES);
      CHECK(!counter.asked, "a repeat in Bitwig");
      esc();
      CHECK(hides == 1 && counter.asked == 1, "the close button: %d requests, asked %d", hides, counter.asked);
      V = nil;
      counter.destroy = YES;
      esc();
      CHECK(hides == 1 && counter.asked == 2 && !W.contentView.subviews.count, "destroyed by the close button");
      esc();
      CHECK(hides == 1 && counter.asked == 2, "Esc after that");
      W.delegate = nil;
      [W close];
      [other close];
      P->destroy(P);
   }
   }

   entry->deinit();
   CHECK(!undoOpen, "an undo change left open");
   CHECK(ran, "no part is called '%s'", only);
   [NSFileManager.defaultManager removeItemAtPath:[NSString stringWithUTF8String:home] error:nil];
   }
   puts("PASS");
   return 0;
}
