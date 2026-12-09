/* The Mono Track editor: one Cocoa view that draws and handles every control.
 *
 * Three values per knob. The needle is the kit value (base). An amber arc goes
 * to a lock sounding now, a violet arc to what the host's modulation adds.
 * Holding a trig (mouse, right-click latch or keyboard) shows that step: its
 * locked knobs light up with inverted labels, like the unit's LCD, the others
 * dim, and turning a knob writes a lock instead of the kit value.
 *
 * A knob's or slider's value lights up under the mouse; a double-click on it types
 * a new one (Enter or a click elsewhere takes it, Esc drops it), a double-click
 * elsewhere on the knob resets it.
 *
 * Each colour has one meaning: white value, amber lock, violet host modulation,
 * red trig, green trigless step, blue a MIDI note landing on a step.
 *
 * While REC is on and the host plays, turning a knob locks the nearest step instead of moving
 * the kit value, a knob held down locks every step the playhead comes to, and ERASE held
 * clears them, as in the unit's LIVE RECORDING.
 *
 * The 16 pads show one page of the pattern's up to 64 steps; SCALE picks the page,
 * the length and the speed, as the unit's SCALE key and SCALE SETUP window do.
 * SPDX-License-Identifier: GPL-3.0-only */
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "mono_track_ui.h"

#ifndef MT_COMMIT
#define MT_COMMIT "unknown"   /* build_macos.sh passes the git commit */
#endif

/* Plug-ins share one host process, and Objective-C classes one namespace: the version keeps builds apart. */
#define MTEditorView MonoExtraEditorView_0_1_0

enum { C_TITLE, C_KNOB, C_TAB, C_SLIDER, C_SWITCH, C_KEYS, C_PAD, C_CLEAR, C_COPY, C_PASTE, C_LEN, C_SPEED, C_PAGE, C_PCOPY, C_PPASTE, C_PLOCKS, C_REC, C_ERASE, C_SETUP, C_CLOSE, C_SIZE, C_KEEP, C_PATTERN, C_GRID, C_GCOPY, C_GPASTE, C_PCHANGE, C_LANE, C_TRACK, C_MACHINE, C_LANES, C_MAX = 160 };
/* Controls of the setup windows have these sections: KIT ASSIGN's KEY VEL and KEY TRK tabs, and the patterns' grid. */
enum { S_VEL = 5, S_KEY = 6, S_PAT = 7 };
static const CGFloat kCellW = 28, kCellH = 22;   /* the grid's cells */
static const CGFloat kPadY = 324, kLaneY = 281, kLaneH = 14;   /* the pads, and the AMP, FILT and LFO lanes over them */
static const CGFloat kDial = 22;   /* a knob's dial, up and down from its centre: the ring of 17, a lock's ring 4 out, 2 wide */
static void patternName(int k, char t[4]) { snprintf(t, 4, "%c%02d", 'A' + k / 16, k % 16 + 1); }
typedef struct { int kind, id, section; NSRect r; const char *label; } Ctl;

static const char *const kSection[4] = {NULL, "AMP", "FILT", "EFX"};   /* the first section is titled with the machine */
static const char *const kSpeed[4] = {"1X", "2X", "3/4X", "3/2X"};
static const char *const kPadKey[16] = {"1", "2", "3", "4", "5", "6", "7", "8", "Q", "W", "E", "R", "T", "Y", "U", "I"};
/* Physical keys, so Shift and non-Latin layouts do not change them. */
enum { K_REC = 16, K_ERASE, K_CLEAR, K_COUNT };   /* after the trigs: A, S and D, the row under them */
static const unsigned short kKeyCode[K_COUNT] = {18, 19, 20, 21, 23, 22, 26, 28, 12, 13, 14, 15, 17, 16, 32, 34, 0, 1, 2};
static const double kTapSeconds = 0.25;   /* shorter is a tap (toggles the trig), longer only shows the step */
static const double kNoteFade = 0.7;      /* seconds a MIDI note's line takes to fade */
static const double kScrollPause = 0.25;  /* a wheel idle this long has finished its scroll */
static const double kScrollLift = 0.05;   /* fingers lifted this long ago, the scroll does not glide on */
static const double kScrollSpan = 1000;   /* points of scroll that sweep a whole range (400 before 0.5.1) */
static const double kPressFlash = 0.15;   /* seconds CPY or PST stays lit after a click */
static const double kGrab = 16;           /* points from a window's edges: near two of them AppKit drags the corner (macOS 27) */
static const double kResizePause = 0.5;   /* seconds after which a resize has settled */
static const double kSettingsPause = 0.5; /* seconds between looks at the settings file */
static const double kRedrawPause = 0.1;   /* seconds until a text left out is tried again */

static NSColor *C(unsigned rgb, double a) {
   return [NSColor colorWithSRGBRed:(rgb >> 16 & 255) / 255.0 green:(rgb >> 8 & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:a];
}
enum : unsigned { BG = 0x141518, PANEL = 0x1d1f24, LINE = 0x31343c, TEXT = 0xd5d8df, MUTED = 0x858a96, VALUE = 0xeef1f6,
                  LOCK = 0xffb020, MOD = 0xb18cff, TRIG = 0xff453a, TRIGLESS = 0x32d74b, NOTE_OFF = 0xffd60a, NOTE = 0x4cc9ff, DARK = 0x101114,
                  FAST = 0xff5fa2, PLUME = 0x8fd3ff };   /* an LFO too quick for its graph's dot to follow; the dot's plume */

/* A file of the user's Library. */
static FILE *libraryFile(const char *name, const char *mode) {
   const char *home = getenv("HOME");   /* not NSHomeDirectory(), so gui_test can point it elsewhere */
   char path[1024];
   if (!home) return NULL;
   snprintf(path, sizeof path, "%s/Library/%s", home, name);
   return fopen(path, mode);
}
/* Problems the editor got past, appended to ~/Library/Logs/Mono Extra.log (first 200 per process). */
static void logLine(NSString *what) {
   static int lines;
   if (lines++ >= 200) return;
   FILE *f = libraryFile("Logs/Mono Extra.log", "a");
   if (!f) return;
   char ts[32];
   const time_t t = time(NULL);
   strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", localtime(&t));
   fprintf(f, "%s pid %d: %s\n", ts, getpid(), what.UTF8String);
   fclose(f);
}

/* The settings outside the projects, every machine's, a line each: the size new instances open at, and whether the
 * precise values are hidden. */
#define SETTINGS "Application Support/Mono Extra.settings"
static uint32_t defaultWidth = MT_GUI_W;   /* as last read or set in this process, for the editors to show */
static struct timespec settingsSeen;       /* the file's time then */
static const char *const kSetting[2] = {"editor_width", "hide_precise"};
enum { S_WIDTH, S_HIDE };
static NSArray<NSString *> *settingsLines(void) {
   char t[8192];
   FILE *f = libraryFile(SETTINGS, "r");
   const size_t n = f ? fread(t, 1, sizeof t, f) : 0;
   if (f) fclose(f);
   return [[[NSString alloc] initWithBytes:t length:n encoding:NSISOLatin1StringEncoding] componentsSeparatedByString:@"\n"];   /* any byte reads, and is written back */
}
static BOOL isSetting(NSString *line, int which) { return [line hasPrefix:[NSString stringWithFormat:@"%s ", kSetting[which]]]; }
static void settingsTime(void) {
   struct stat st;
   const char *home = getenv("HOME");
   char path[1024];
   snprintf(path, sizeof path, "%s/Library/" SETTINGS, home ? home : "");
   settingsSeen = stat(path, &st) ? (struct timespec){0, 0} : st.st_mtimespec;
}
void mt_gui_read_settings(void) {
   int v[2] = {0, 0};
   settingsTime();   /* first: a change in between is seen again */
   @autoreleasepool {
      for (NSString *line in settingsLines())
         for (int k = 0; k < 2; ++k) if (isSetting(line, k)) v[k] = [line substringFromIndex:strlen(kSetting[k])].intValue;
   }
   defaultWidth = v[S_WIDTH] > 0 ? (uint32_t)v[S_WIDTH] : MT_GUI_W;
   mt_ui_hide_precise(v[S_HIDE] > 0);
}
uint32_t mt_gui_default_width(void) { mt_gui_read_settings(); return defaultWidth; }
/* Another process's instances share the file. */
static void followSettings(void) {
   const struct timespec was = settingsSeen;
   settingsTime();
   if (settingsSeen.tv_sec != was.tv_sec || settingsSeen.tv_nsec != was.tv_nsec) mt_gui_read_settings();
}
/* The width's line first, where versions before 0.14.0 look; lines it does not know stay. */
static BOOL saveSetting(int which, unsigned v) {
   NSMutableArray<NSString *> *lines = [NSMutableArray new];
   NSString *mine = [NSString stringWithFormat:@"%s %u", kSetting[which], v];
   for (NSString *line in settingsLines()) if (line.length && !isSetting(line, which)) [lines addObject:line];
   if (which == S_WIDTH) [lines insertObject:mine atIndex:0];
   else [lines addObject:mine];
   FILE *f = libraryFile(SETTINGS, "w");
   if (!f) return NO;
   BOOL wrote = YES;
   for (NSString *line in lines) wrote = fprintf(f, "%s\n", [line cStringUsingEncoding:NSISOLatin1StringEncoding]) > 0 && wrote;
   return !fclose(f) && wrote;
}

/* Each font is asked for once and kept: asked for at every drawing, macOS returned none about once in
 * half a million calls, for a few ms (gui_test, eight at a time). */
static NSFont *mono(CGFloat size, NSFontWeight w) {
   static NSMutableDictionary<NSNumber *, NSFont *> *kept;
   if (!kept) kept = [NSMutableDictionary new];
   NSNumber *key = @(size * 100 + w);   /* a weight is within +-1 */
   NSFont *f = kept[key];
   if (!f && (f = [NSFont monospacedSystemFontOfSize:size weight:w])) kept[key] = f;
   return f;
}
static BOOL textMissed;   /* the drawing in progress left a text out */
static void drawText(const char *s, NSRect r, CGFloat size, NSFontWeight w, NSColor *color, NSTextAlignment align) {
   NSFont *font = mono(size, w);
   NSMutableParagraphStyle *p = [NSMutableParagraphStyle new];
   if (!font || !color || !p) {   /* a nil in the literal below throws, and AppKit then kills the host (2026-11-27) */
      textMissed = YES;
      static time_t said;   /* one line a second: a failing redraw skips every text */
      if (time(NULL) != said) {
         said = time(NULL);
         logLine([NSString stringWithFormat:@"drawText \"%s\" skipped: font %p, color %p, style %p", s, font, color, p]);
      }
      return;
   }
   p.alignment = align;
   p.lineBreakMode = NSLineBreakByClipping;
   NSDictionary *a = @{NSFontAttributeName: font, NSForegroundColorAttributeName: color, NSParagraphStyleAttributeName: p};
   [[NSString stringWithUTF8String:s] drawInRect:r withAttributes:a];
}
static void fillRound(NSRect r, CGFloat radius, NSColor *c) {
   [c setFill];
   [[NSBezierPath bezierPathWithRoundedRect:r xRadius:radius yRadius:radius] fill];
}
static void strokeRound(NSRect r, CGFloat radius, CGFloat width, NSColor *c) {
   [c setStroke];
   NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:NSInsetRect(r, width / 2, width / 2) xRadius:radius yRadius:radius];
   p.lineWidth = width;
   [p stroke];
}
static double knobAngle(double f) { return (135.0 + 270.0 * f) * M_PI / 180.0; }   /* y grows downward */
static void arc(CGContextRef g, CGPoint o, double r, double f0, double f1, CGFloat width, NSColor *c) {
   const double a0 = knobAngle(fmin(f0, f1)), a1 = knobAngle(fmax(f0, f1));
   CGContextSetStrokeColorWithColor(g, c.CGColor);
   CGContextSetLineWidth(g, width);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextBeginPath(g);
   CGContextAddArc(g, o.x, o.y, r, a0, a1, 0);
   CGContextStrokePath(g);
}
static void dot(CGContextRef g, CGPoint o, double r, double f, double size, NSColor *c) {
   const double a = knobAngle(f);
   CGContextSetFillColorWithColor(g, c.CGColor);
   CGContextFillEllipseInRect(g, CGRectMake(o.x + r * cos(a) - size, o.y + r * sin(a) - size, 2 * size, 2 * size));
}

/* The pin's handle in an LFO tab's top-left corner, and where PTCH, which has no knob, can be
 * dropped: beside the tabs, there only during a drag. */
/* An LFO's SPD: the cycle beside it can be typed, and then it sets MULT too. */
static BOOL isSpeed(int ident) { return ident >= P_LFO && ident < P_LEVEL && (ident - P_LFO) % 8 == 5; }
static NSRect pinRect(int l) { return NSMakeRect(977 + 76 * l, 16, 13, 14); }
static NSRect pitchRect(void) { return NSMakeRect(912, 19, 56, 22); }

/* A machine's icon, 26 x 16 at o, for the machines in mono_track.h's order: GND's and SWAVE's wave,
 * FM+'s modulators into the carrier, what an effect does to the sound. */
static void drawIcon(int machine, NSPoint o, NSColor *color) {
   NSBezierPath *b = [NSBezierPath bezierPath];
   void (^m)(double, double) = ^(double x, double y) { [b moveToPoint:NSMakePoint(o.x + x, o.y + y)]; };
   void (^l)(double, double) = ^(double x, double y) { [b lineToPoint:NSMakePoint(o.x + x, o.y + y)]; };
   void (^ring)(double, double, double) = ^(double x, double y, double r) {
      [b appendBezierPathWithOvalInRect:NSMakeRect(o.x + x - r, o.y + y - r, 2 * r, 2 * r)];
   };
   void (^curve)(double (^)(double)) = ^(double (^y)(double)) {
      for (int i = 0; i <= 78; ++i) if (i) l(i / 3.0, y(i / 78.0)); else m(0, y(0));
   };
   double width = 1.5;
   [color set];
   switch (machine) {
   case 21: m(0, 8); l(26, 8); break;                                         /* GND GND: nothing */
   case 0: curve(^(double x) { return 8 - 6 * sin(2 * M_PI * x); }); break;   /* GND SIN */
   case 1: {                                                                  /* GND NOIS */
      static const double n[14] = {8, 4, 11, 2, 9, 14, 5, 12, 1, 10, 6, 15, 3, 8};
      for (int i = 0; i < 14; ++i) if (i) l(2 * i, n[i]); else m(0, n[0]);
      break;
   }
   case 2: m(0, 14); l(13, 2); l(13, 14); l(26, 2); l(26, 14); break;         /* SWAVE SAW */
   case 3:                                                                    /* SWAVE PULS */
      m(0, 14); l(0, 2); l(4, 2); l(4, 14); l(13, 14); l(13, 2); l(17, 2); l(17, 14); l(26, 14);
      break;
   case 4:                                                                    /* SWAVE ENS: a chord of waves */
      for (int k = 0; k < 3; ++k) curve(^(double x) { return 3 + 5 * k - 1.8 * sin(2 * M_PI * (2 + k) * x); });
      break;
   case 5: case 6: case 7: {   /* FM+ STAT, PAR, DYN: one operator of STAT (1) and DYN (2) feeds itself back; DYN's 1 has envelopes */
      const int ops = machine == 6 ? 3 : 2;
      for (int k = 0; k < ops; ++k) {
         const double y = ops == 3 ? 2 + 6 * k : 4 + 8 * k;
         ring(7, y, 2);
         if ((machine == 5 && k == 0) || (machine == 7 && k == 1)) ring(3, y, 2);
         m(9, y);
         if (machine == 7 && k == 0) [b curveToPoint:NSMakePoint(o.x + 21, o.y + 4) controlPoint1:NSMakePoint(o.x + 12, o.y - 1) controlPoint2:NSMakePoint(o.x + 20, o.y - 1)];
         else l(18, 8);
      }
      [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(o.x + 17.5, o.y + 4, 8, 8)] fill];
      width = 1.2;
      break;
   }
   case 8: m(1, 8); l(25, 8); m(20, 3.5); l(25, 8); l(20, 12.5); break;       /* FX THRU */
   case 9:                                                                    /* FX REVERB: echoes dying away */
      for (int k = 0; k < 9; ++k) { m(1 + 3 * k, 15); l(1 + 3 * k, 15 - 14 * exp(-k / 3.0)); }
      break;
   case 10:                                                                   /* FX CHORUS: the sound's three moving copies */
      for (int k = 0; k < 3; ++k) curve(^(double x) { return 8 - 6 * sin(2 * M_PI * (x - 0.11 * (k - 1))); });
      width = 1.1;
      break;
   case 11: m(1, 1); l(1, 15); l(25, 15); m(1, 15); l(12, 5); l(25, 2.5); break;   /* FX DYNAMIX: out against in */
   case 12: m(0, 8); l(6.5, 8); ring(13, 8, 6.5); m(19.5, 8); l(26, 8); m(10, 5); l(16, 11); m(16, 5); l(10, 11); break;   /* FX RINGMOD */
   case 13:                                                                   /* FX PHASER: six all-pass stages, three notches */
      curve(^(double x) { double y = 2.5; for (int k = 0; k < 3; ++k) y += 11.5 * exp(-pow((x - 0.18 - 0.32 * k) / 0.035, 2)); return y; });
      break;
   case 14: curve(^(double x) { return 14.5 - 12.5 / (1 + 12 * pow(sin(4 * M_PI * (x - 0.125)), 2)); }); break;   /* FX FLANGER: a comb's peaks */
   case 15:                                                                   /* VO-6: a voice's formants */
      curve(^(double x) { return 14 - 11.5 * exp(-pow((x - 0.2) / 0.08, 2)) - 8 * exp(-pow((x - 0.52) / 0.07, 2)) - 4.5 * exp(-pow((x - 0.82) / 0.06, 2)); });
      break;
   }
   b.lineWidth = width;
   b.lineJoinStyle = NSLineJoinStyleRound;
   b.lineCapStyle = NSLineCapStyleRound;
   [b stroke];
}

@interface MTEditorView : NSView <NSTextFieldDelegate>
- (instancetype)initWithPlugin:(const clap_plugin_t *)plugin ui:(MtUi *)ui;
- (void)startRefresh;
- (void)stopRefresh;
- (void)closeEditing;
- (void)takeKeys;
- (void)resized;
- (void)holdEdges;
- (int)draggedWidth:(BOOL)w height:(BOOL)h;
@end

@implementation MTEditorView {
   const clap_plugin_t *_p;
   const clap_plugin_params_t *_params;
   MtUi *_ui;
   clap_param_info_t _info[NPARAM];
   Ctl _c[C_MAX];
   int _n, _tab;
   uint64_t _sig[C_MAX];
   BOOL _keys;
   BOOL _focus;         /* the window had the keys when last drawn */
   unsigned _heldMouse, _heldKey, _heldLatch, _edited, _downShift;   /* step masks; _downShift: pressed with Shift */
   uint32_t _keySeen;                    /* the host notes seen (MtUi.keys_count) */
   int _erasing;        /* what holds ERASE: 1 the mouse, 2 its key */
   int _recBy;          /* what pressed REC last and is still down, as above, or 0 */
   NSTimeInterval _recAt;
   NSTimeInterval _downAt[16], _noteAt[UI_STEPS];
   uint32_t _noteSeen[UI_STEPS];
   int _page;           /* the page the pads show */
   int _laneSet;        /* what the lanes over the pads are: 0 the AMP, FILT and LFO trigs, 1 the track's slide and swing tracks (Mono Super) */
   BOOL _pageSel;       /* it is selected, by a right-click: its CPY and PST are shown */
   int _setup;          /* the setup window open: 0 VEL, 1 KEY, 2 the patterns' grid, -1 none */
   int _grid, _cursor, _gridHover;   /* the grid: its control, the pattern CPY and PST act on, the one under the pointer or -1 */
   uint64_t _has[2];    /* the patterns with something, as last looked at, */
   NSTimeInterval _hasAt;   /* and when to look again */
   int _hover;          /* the control whose value (or the size sign) is under the mouse, or -1 */
   NSMenu *_menu;       /* the size sign's, while it is open */
   int _list, _listId, _listNow, _listRow;   /* a list open on control _list, for parameter _listId: the value shown, the line under the pointer, */
   uint64_t _listSteps; /* or the locks of these steps, held when it opened, */
   NSRect _listBox;     /* where it is */
   NSTextField *_field; /* a value being typed: for control _fieldCtl, parameter _fieldId, */
   int _fieldCtl, _fieldId;
   uint64_t _fieldSteps;   /* or the locks of these steps, held when it opened */
   double _lenValue;    /* LEN's drag or scroll, between whole steps */
   int _dragCtl, _dragId;
   BOOL _dragMoved, _dragGesture, _dragRec, _scrollIsLock, _scrollRec, _scrollDead, _scrollTouch, _scrollFlip;
   int _recValue;                        /* what a knob turned while recording locked last */
   unsigned _dragHeld, _scrollHeld;      /* the trigs held when this twist began */
   int _flashCtl;
   NSTimeInterval _flashAt, _scrollLast;
   double _dragValue;
   NSPoint _dragLast;
   int _scrollId;
   int8_t _rnd[3][8];   /* RND's steps as drawn: frozen while the LFO is too fast to follow */
   double _fast[3];     /* how fast each LFO graph shows its LFO, eased (lfoHz) */
   int32_t _seenPos[3];
   NSTimeInterval _movedAt[3], _lfoTick;
   double _scrollValue;
   NSTimeInterval _scrollUntil;
   NSRect _liveFrame, _liveLast;   /* the window's frame when its live resize began or Option changed, and after its last step */
   int _liveSides, _liveEdges;   /* what the drag moves: 1 the width, 2 the height; 1 the left edge, 2 the top */
   BOOL _liveSeen, _liveMid, _liveShift;   /* the pointer was where it was grabbed; Option is down; Shift was */
   NSTimeInterval _resizedAt;   /* when the host last resized it, until the size has settled; else 0 */
   NSTimeInterval _redrawAt;    /* when to draw again, after a drawing that left a text out; else 0 */
   NSTimeInterval _settingsAt;  /* when to look at the settings file again */
   int _pin;            /* the LFO whose pin is on its way to a knob, or -1 */
   BOOL _pinLoose;      /* by a right-click: no button is down, and a press on a knob drops it */
   BOOL _pinPressed;    /* such a press dropped it: the second press of a double-click is not one */
   int _pinPage, _pinDest;   /* where it points now; page -1: nowhere, so as it was */
   int _pinOver;        /* the knob under it */
   NSPoint _pinAt;
   id _refresh, _escape;
   int _track;          /* SUPER: the track this editor is of, else -1 */
}

- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (BOOL)acceptsFirstResponder { return _keys; }

- (void)add:(int)kind id:(int)ident section:(int)section rect:(NSRect)r label:(const char *)label {
   _c[_n++] = (Ctl){kind, ident, section, r, label};
}

- (instancetype)initWithPlugin:(const clap_plugin_t *)plugin ui:(MtUi *)ui {
   if (!(self = [super initWithFrame:NSMakeRect(0, 0, MT_GUI_W, MT_GUI_H)])) return nil;
   _p = plugin;
   _ui = ui;
   _params = plugin->get_extension(plugin, CLAP_EXT_PARAMS);
   for (int i = 0; i < NPARAM; ++i) _params->get_info(plugin, (clap_id)i, &_info[i]);
   _dragCtl = _dragId = _scrollId = _flashCtl = _setup = _hover = _fieldCtl = _pin = _list = _gridHover = -1;
   _track = mt_ui_track(plugin);
   _keys = !mt_ui_keys_off(plugin);   /* on, unless DEFAULT kept it off in this instance */
   _keySeen = atomic_load_explicit(&ui->keys_count, memory_order_acquire);
   [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
                                                      options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect
                                                        owner:self userInfo:nil]];

   for (int s = 0; s < 5; ++s) {
      const CGFloat x = 16 + 240 * s;
      /* SUPER: the machine's name is the button that picks it */
      if (s < 4) [self add:s == 0 && _track >= 0 ? C_MACHINE : C_TITLE id:0 section:s rect:NSMakeRect(x, 12, 228, 30) label:s ? kSection[s] : _p->desc->name + strlen("Mono Track ")];
      for (int k = 0; k < 8; ++k)
         [self add:C_KNOB id:s < 4 ? s * 8 + k : k section:s
              rect:NSMakeRect(x + 6 + (k % 4) * 54, 52 + (k / 4) * 106, 54, 104) label:NULL];
   }
   static const char *const tabs[3] = {"LFO1", "LFO2", "LFO3"};
   for (int l = 0; l < 3; ++l) [self add:C_TAB id:l section:4 rect:NSMakeRect(976 + 76 * l, 16, 76, 28) label:tabs[l]];

   [self add:C_SIZE id:0 section:0 rect:NSMakeRect(176, 0, 72, 14) label:NULL];   /* beside the version */

   const CGFloat rx = 1224, rw = 128;
   CGFloat ry = 12;
   const CGFloat rowH = 53;
   [self add:C_SLIDER id:P_LEVEL section:0 rect:NSMakeRect(rx, ry, rw, 44) label:"TRK LV"]; ry += rowH;
   [self add:C_SETUP id:0 section:0 rect:NSMakeRect(rx, ry, 62, 44) label:"VEL"];   /* the first is titled ASSIGN for both */
   [self add:C_SETUP id:1 section:0 rect:NSMakeRect(rx + 66, ry, 62, 44) label:"KEY"]; ry += rowH;
   [self add:C_PATTERN id:0 section:0 rect:NSMakeRect(rx, ry, rw, 44) label:"PATTERN"]; ry += rowH;
   [self add:C_SLIDER id:P_BEND section:0 rect:NSMakeRect(rx, ry, rw, 44) label:"BEND"]; ry += rowH;
   [self add:C_SLIDER id:P_MTUNE section:0 rect:NSMakeRect(rx, ry, rw, 44) label:"MAST TUN"]; ry += rowH;
   static const char *const tracks[6] = {"1", "2", "3", "4", "5", "6"};
   if (_track < 0) [self add:C_SWITCH id:P_POLY section:0 rect:NSMakeRect(rx, ry, rw, 44) label:"POLY"];
   else for (int k = 0; k < 6; ++k) [self add:C_TRACK id:k section:0 rect:NSMakeRect(rx + 21.6 * k, ry, 20, 44) label:tracks[k]];   /* SUPER has no POLY: its six tracks, titled TRACK */
   ry += rowH;
   [self add:C_KEEP id:0 section:0 rect:NSMakeRect(rx + rw - 52, ry + 17, 52, 24) label:"DEFAULT"];   /* first: a click there is its own */
   [self add:C_KEYS id:0 section:0 rect:NSMakeRect(rx, ry, rw, 44) label:"KEYBOARD CAPTURE"];

   for (int i = 0; i < 16; ++i) {
      const CGFloat cx = i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8);
      [self add:C_PAD id:i section:0 rect:NSMakeRect(cx - 24, kPadY, 48, 84) label:kPadKey[i]];
      [self add:C_COPY id:i section:0 rect:NSMakeRect(cx - 26, kPadY + 84, 25, 20) label:"CPY"];
      [self add:C_PASTE id:i section:0 rect:NSMakeRect(cx + 1, kPadY + 84, 25, 20) label:"PST"];
   }
   static const char *const lanes[3] = {"AMP", "FILT", "LFO"};   /* each a row of 16 cells, one over each pad */
   for (int k = 0; k < 3; ++k) [self add:C_LANE id:k section:0 rect:NSMakeRect(19, kLaneY + kLaneH * k, 888, kLaneH - 1) label:lanes[k]];
   if (_track >= 0) [self add:C_LANES id:0 section:0 rect:NSMakeRect(936, 325, 54, 18) label:NULL];   /* SUPER: the lanes as the trigs, or as the slide and swing tracks */
   [self add:C_SWITCH id:P_TRIG_SYN section:1 rect:NSMakeRect(936, 294, 60, 26) label:"AMP"];   /* SYN before 0.23.0: the machine with the AMP envelope, the unit's AMP trig */
   [self add:C_SWITCH id:P_TRIG_FILT section:1 rect:NSMakeRect(1000, 294, 60, 26) label:"FILT"];
   [self add:C_SWITCH id:P_TRIG_LFO section:1 rect:NSMakeRect(1064, 294, 60, 26) label:"LFO"];
   [self add:C_SWITCH id:P_LOCK_END section:1 rect:NSMakeRect(1136, 294, 76, 26) label:"NOTE ENDS"];
   [self add:C_CLEAR id:0 section:0 rect:NSMakeRect(1136, 346, 76, 26) label:"CLR LOCKS"];
   [self add:C_REC id:0 section:0 rect:NSMakeRect(1136, 324, 32, 18) label:"REC"];
   [self add:C_ERASE id:0 section:0 rect:NSMakeRect(1171, 324, 41, 18) label:"ERASE"];
   [self add:C_LEN id:0 section:0 rect:NSMakeRect(936, 346, 48, 26) label:"LEN"];
   [self add:C_SPEED id:0 section:0 rect:NSMakeRect(988, 346, 38, 26) label:NULL];
   static const char *const pages[4] = {"1", "2", "3", "4"};
   for (int k = 0; k < 4; ++k) [self add:C_PAGE id:k section:0 rect:NSMakeRect(1030 + 24 * k, 346, 22, 26) label:pages[k]];
   [self add:C_PCOPY id:0 section:0 rect:NSMakeRect(994, 325, 30, 18) label:"CPY"];
   [self add:C_PPASTE id:0 section:0 rect:NSMakeRect(1028, 325, 30, 18) label:"PST"];
   [self add:C_PLOCKS id:0 section:0 rect:NSMakeRect(1062, 325, 62, 18) label:"PST LOCKS"];
   /* the setup windows, as the unit's ASSIGN window lays out its tabs: rows 1 and 2 of PAGE DEST ADD; KEY TRK adds HPF and LPF */
   for (int w = 0; w < 2; ++w) {
      const NSRect r = [self setupRect:w];
      for (int k = 0; k < 6; ++k)
         [self add:C_KNOB id:P_ASSIGN + 6 * w + k section:S_VEL + w
              rect:NSMakeRect(r.origin.x + 8 + 54 * (k % 3), r.origin.y + 42 + 104 * (k / 3), 54, 104) label:NULL];
      [self add:C_CLOSE id:w section:S_VEL + w rect:NSMakeRect(NSMaxX(r) - 28, r.origin.y + 4, 22, 22) label:NULL];
   }
   /* the patterns' grid: banks A-H down, 1-16 across, CPY and PST under it */
   const NSRect pw = [self setupRect:2];
   [self add:C_CLOSE id:2 section:S_PAT rect:NSMakeRect(NSMaxX(pw) - 28, pw.origin.y + 4, 22, 22) label:NULL];
   _grid = _n;
   [self add:C_GRID id:0 section:S_PAT rect:NSMakeRect(pw.origin.x + 8, pw.origin.y + 38, 22 + 16 * kCellW, 8 * kCellH) label:NULL];
   [self add:C_GCOPY id:0 section:S_PAT rect:NSMakeRect(pw.origin.x + 32, NSMaxY(pw) - 30, 30, 18) label:"CPY"];
   [self add:C_GPASTE id:0 section:S_PAT rect:NSMakeRect(pw.origin.x + 66, NSMaxY(pw) - 30, 30, 18) label:"PST"];
   [self add:C_PCHANGE id:0 section:S_PAT rect:NSMakeRect(NSMaxX(pw) - 106, NSMaxY(pw) - 30, 54, 18) label:"AT END"];   /* PATTERN CHANGE, named beside them */
   [self add:C_PCHANGE id:1 section:S_PAT rect:NSMakeRect(NSMaxX(pw) - 48, NSMaxY(pw) - 30, 40, 18) label:"NOW"];
   const NSRect key = [self setupRect:1];
   [self add:C_SWITCH id:P_HPKEY section:S_KEY rect:NSMakeRect(key.origin.x + 180, key.origin.y + 70, 64, 44) label:"HPF"];
   [self add:C_SWITCH id:P_LPKEY section:S_KEY rect:NSMakeRect(key.origin.x + 180, key.origin.y + 174, 64, 44) label:"LPF"];
   return self;
}

/* ---- what the controls show --------------------------------------------------- */

- (unsigned)held { return _heldMouse | _heldKey | _heldLatch; }
- (int)stepOf:(int)pad { return UI_PAGE * _page + pad; }
/* The pattern shown: the one playing. Each edit takes it once, as the playing one may change meanwhile. */
- (MtPattern *)pat { return &_ui->pat[atomic_load_explicit(&_ui->cur, memory_order_relaxed)]; }
- (int)length { return atomic_load_explicit(&[self pat]->length, memory_order_relaxed); }
- (int)lastPage { return ([self length] - 1) / UI_PAGE; }
- (int)playing { return atomic_load_explicit(&_ui->step, memory_order_relaxed); }
- (int)paramOf:(const Ctl *)c { return c->kind == C_KNOB && c->section == 4 ? P_LFO + _tab * 8 + c->id : c->id; }
- (double)base:(int)ident { double v = 0; _params->get_value(_p, (clap_id)ident, &v); return v; }
/* A setup window, over the LFO page, its right edge by the track column. */
- (NSRect)setupRect:(int)w { const CGFloat width = w == 2 ? 484 : w ? 254 : 178;   /* the grid covers EFX too */ return NSMakeRect(1214 - width, 12, width, 254); }   /* over the tabs too, and down to the panels' bottom */
/* Whether a control is on screen: a setup window's only while it is open. */
- (BOOL)visible:(const Ctl *)c { return c->section < S_VEL || c->section - S_VEL == _setup; }
- (int)lockAt:(int)step id:(int)ident { return atomic_load_explicit(&[self pat]->lock[step][ident], memory_order_relaxed); }
/* The first held step's lock on this parameter, or -1. */
- (int)heldLock:(int)ident {
   const unsigned h = [self held];
   if (ident >= UI_LOCKS) return -1;
   for (int t = 0; t < UI_PAGE; ++t)
      if (h >> t & 1) { const int v = [self lockAt:[self stepOf:t] id:ident]; if (v >= 0) return v; }
   return -1;
}
- (int)activeLock:(int)ident { return ident < UI_LOCKS ? atomic_load_explicit(&_ui->active[ident], memory_order_relaxed) : -1; }
- (BOOL)armed { return atomic_load_explicit(&_ui->rec, memory_order_relaxed); }
- (BOOL)recording { return [self armed] && [self playing] >= 0; }
/* Where a knob starts from while recording: what sounds, without the modulation. */
- (double)sounding:(int)ident {
   const int live = atomic_load_explicit(&_ui->live[ident], memory_order_relaxed), a = live >= 0 ? live : [self activeLock:ident];
   return a >= 0 ? a : [self base:ident];
}
/* A knob dragged, or scrolled while recording, which is the same. */
- (BOOL)turning:(int)ident { return ident == _dragId || (_scrollRec && ident == _scrollId); }
- (double)mod:(int)ident { return ident <= P_LEVEL ? atomic_load_explicit(&_ui->mod[ident], memory_order_relaxed) : 0; }
/* Needle: the base, or while a step is held, what that step locks. A drag owns only this value. */
- (double)shown:(int)ident {
   if ([self turning:ident]) return [self clampTo:ident value:ident == _dragId ? _dragValue : _scrollValue];   /* the float is only the drag's memory: a stepped knob shows its step */
   const int lock = [self heldLock:ident];
   return lock >= 0 ? lock : [self base:ident];
}
- (double)clampTo:(int)ident value:(double)v {
   const clap_param_info_t *i = &_info[ident];
   v = fmin(fmax(v, i->min_value), i->max_value);
   return i->flags & CLAP_PARAM_IS_STEPPED ? round(v) : v;
}
/* What sounds: a sounding lock replaces the base; the host's modulation adds to either. */
- (double)effective:(int)ident shown:(double)b {
   const int active = [self held] ? -1 : [self activeLock:ident];
   return [self clampTo:ident value:(active >= 0 ? active : b) + [self mod:ident]];
}
- (double)fraction:(int)ident value:(double)v {
   const clap_param_info_t *i = &_info[ident];
   return i->max_value > i->min_value ? (v - i->min_value) / (i->max_value - i->min_value) : 0;
}
/* A step's trig byte, as the unit's: AMP 1, FILT 2, LFO 4, NOTE OFF 8, trigless 0x40. */
- (unsigned)bits:(int)step {
   static const unsigned bit[UI_MASKS] = {1, 2, 4, 8, 0x40};
   unsigned b = 0;
   for (int m = 0; m < UI_MASKS; ++m) if (atomic_load_explicit(&[self pat]->mask[m], memory_order_relaxed) >> step & 1) b |= bit[m];
   return b;
}
- (int)lastKey {
   const uint32_t n = atomic_load_explicit(&_ui->keys_count, memory_order_acquire);
   return n ? (int)(atomic_load_explicit(&_ui->keys_in[(n - 1) % 8], memory_order_relaxed) & 0x7f) : 60;
}
- (unsigned)stepPages:(int)step {
   unsigned pages = 0;
   for (int id = 0; id < UI_LOCKS; ++id)
      if ([self lockAt:step id:id] >= 0) pages |= 1u << (id >> 3);
   return pages;
}
- (int)heldLocksInSection:(int)section lfo:(int)l {
   int n = 0;
   const int first = section < 4 ? section * 8 : P_LFO + l * 8;
   for (int k = 0; k < 8; ++k)
      if ([self heldLock:first + k] >= 0) ++n;
   return n;
}

/* ---- drawing -------------------------------------------------------------------- */

- (void)drawRect:(NSRect)dirty {
   (void)dirty;
   textMissed = NO;
   @try {
      [self drawAll];
   } @catch (NSException *e) {   /* thrown out of drawRect:, it ends the host process and every plug-in in it */
      logLine([NSString stringWithFormat:@"drawRect: %@: %@\n%@", e.name, e.reason, e.callStackSymbols]);
   }
   if (textMissed) _redrawAt = CACurrentMediaTime() + kRedrawPause;
}
- (void)drawAll {
   CGContextRef g = NSGraphicsContext.currentContext.CGContext;
   [C(BG, 1) setFill];
   NSRectFill(self.bounds);
   if ([self focused]) strokeRound(self.bounds, 0, 1, C(VALUE, 0.45));
   for (int s = 0; s < 5; ++s) {
      const NSRect r = NSMakeRect(16 + 240 * s, 44, 228, 222);
      fillRound(r, 6, C(PANEL, 1));
      strokeRound(r, 6, 1, C(LINE, 1));
   }
   drawText("MIDI TRIGS", NSMakeRect(936, 278, 188, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   drawText("LOCKS", NSMakeRect(1136, 278, 76, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   drawText("SCALE", NSMakeRect(936, 330, 188, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   char about[64];   /* barely there: the version and the commit it was built from */
   snprintf(about, sizeof about, "Mono Extra %s (%s)", _p->desc->version, MT_COMMIT);
   drawText(about, NSMakeRect(16, 2, 300, 12), 9, NSFontWeightRegular, C(MUTED, 0.3), NSTextAlignmentLeft);   /* above SYN, clear of the pads' CPY/PST */
   for (int i = 0; i < _n; ++i)
      if (_c[i].section < S_VEL) [self drawCtl:i context:g];
   if (_pin >= 0) [self drawPin:g];
   [self drawList];
   if (_setup < 0) return;
   const NSRect w = [self setupRect:_setup];
   if (![self needsToDrawRect:NSInsetRect(w, -6, -6)]) return;
   fillRound(NSOffsetRect(NSInsetRect(w, -2, -2), 0, 3), 10, C(DARK, 0.7));   /* a shadow, so the window reads as on top */
   fillRound(w, 8, C(PANEL, 1));
   strokeRound(w, 8, 1, C(MUTED, 1));
   drawText(_setup == 2 ? "PATTERN" : _setup ? "KEY SETUP" : "VEL SETUP", NSMakeRect(w.origin.x + 12, w.origin.y + 8, 140, 15), 11, NSFontWeightSemibold, C(TEXT, 1), NSTextAlignmentLeft);
   [C(LINE, 1) setFill];
   NSRectFill(NSMakeRect(w.origin.x + 1, w.origin.y + 29, w.size.width - 2, 1));
   if (_setup == 2) drawText("CHANGE", NSMakeRect(NSMaxX(w) - 172, NSMaxY(w) - 27, 60, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentRight);
   for (int i = 0; i < _n; ++i)
      if (_c[i].section == S_VEL + _setup) [self drawCtl:i context:g];
}
- (void)drawCtl:(int)i context:(CGContextRef)g {
   const Ctl *c = &_c[i];
   if (![self needsToDrawRect:NSInsetRect(c->r, -3, -3)]) return;
   {
      switch (c->kind) {
      case C_TITLE: case C_MACHINE: [self drawTitle:c]; break;
      case C_TRACK: [self drawTrackButton:c]; break;
      case C_KNOB: [self drawKnob:c context:g]; break;
      case C_TAB: [self drawTab:c]; break;
      case C_SLIDER: [self drawSlider:c]; break;
      case C_SWITCH: case C_KEYS: [self drawSwitch:c]; break;
      case C_KEEP: [self drawKeep:c]; break;
      case C_PAD: [self drawPad:c]; break;
      case C_CLEAR: [self drawClear:c]; break;
      case C_COPY: case C_PASTE: case C_PCOPY: case C_PPASTE: case C_PLOCKS: case C_GCOPY: case C_GPASTE: [self drawCopyButton:c index:i]; break;
      case C_PATTERN: [self drawPatternButton:c]; break;
      case C_GRID: [self drawGrid:c]; break;
      case C_PCHANGE: [self drawChange:c]; break;
      case C_LANE: [self drawLane:c]; break;
      case C_LEN: case C_SPEED: case C_PAGE: [self drawScale:c]; break;
      case C_REC: case C_ERASE: [self drawRec:c]; break;
      case C_LANES:
         if (_laneSet) fillRound(c->r, 3, C(TEXT, 0.9)); else strokeRound(c->r, 3, 1, C(TEXT, 0.9));
         drawText(_laneSet ? "SLD SWG" : "TRIGS", NSMakeRect(c->r.origin.x, c->r.origin.y + c->r.size.height / 2 - 6, c->r.size.width, 13), 9, NSFontWeightSemibold,
                  _laneSet ? C(DARK, 1) : C(TEXT, 1), NSTextAlignmentCenter);
         break;
      case C_SETUP: [self drawSetupButton:c]; break;
      case C_SIZE: [self drawSize:c]; break;
      case C_CLOSE:
         drawText("\u00d7", NSMakeRect(c->r.origin.x, c->r.origin.y + 1, c->r.size.width, 18), 15, NSFontWeightRegular, C(MUTED, 1), NSTextAlignmentCenter);
         break;
      }
   }
}
/* SUPER's six tracks under TRACK: the one this editor is of is lit; another's button brings its editor. */
- (void)drawTrackButton:(const Ctl *)c {
   const BOOL on = c->id == _track;
   const NSRect box = [self boxOf:c];
   if (c->id == 0) drawText("TRACK", NSMakeRect(c->r.origin.x, c->r.origin.y, 128, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   if (on) fillRound(box, 5, C(VALUE, 1));
   else strokeRound(box, 5, 1, C(MUTED, 0.8));
   drawText(c->label, NSMakeRect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, NSFontWeightSemibold, on ? C(DARK, 1) : C(TEXT, 0.85), NSTextAlignmentCenter);
}
/* VEL and KEY under ASSIGN: a button that opens its setup window, lit while it is open. */
- (void)drawSetupButton:(const Ctl *)c {
   const BOOL open = _setup == c->id;
   const NSRect box = [self boxOf:c];
   if (c->id == 0) drawText("ASSIGN", NSMakeRect(c->r.origin.x, c->r.origin.y, c->r.size.width, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   if (open) fillRound(box, 5, C(VALUE, 1));
   else strokeRound(box, 5, 1, C(MUTED, 0.8));
   drawText(c->label, NSMakeRect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, NSFontWeightSemibold,
            open ? C(DARK, 1) : C(TEXT, 0.85), NSTextAlignmentCenter);
}
/* ---- the patterns ----------------------------------------------------------- */

- (int)patNow { return atomic_load_explicit(&_ui->cur, memory_order_relaxed); }
- (int)patNext { return atomic_load_explicit(&_ui->next, memory_order_relaxed); }
/* PATTERN: the one playing, and the one waiting for its end; lit while the grid is open. */
- (void)drawPatternButton:(const Ctl *)c {
   const BOOL open = _setup == 2;
   const NSRect box = [self boxOf:c];
   drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y, c->r.size.width, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   if (open) fillRound(box, 5, C(VALUE, 1));
   else strokeRound(box, 5, 1, C(MUTED, 0.8));
   char now[4], next[4], t[16];
   patternName([self patNow], now);
   patternName([self patNext], next);
   if ([self patNext] != [self patNow]) snprintf(t, sizeof t, "%s \u2192 %s", now, next);
   else snprintf(t, sizeof t, "%s", now);
   drawText(t, NSMakeRect(box.origin.x, box.origin.y + 4, box.size.width, 15), 11, NSFontWeightSemibold, open ? C(DARK, 1) : C(TEXT, 0.85), NSTextAlignmentCenter);
}
- (BOOL)has:(int)k { return _has[k >> 6] >> (k & 63) & 1; }
/* Which patterns have something: looked at while the grid is open, four times a second, the scan being 128 patterns long. */
- (void)followPatterns {
   if (_setup != 2 || CACurrentMediaTime() < _hasAt) return;
   _hasAt = CACurrentMediaTime() + 0.25;
   _has[0] = _has[1] = 0;
   for (int k = 0; k < UI_PATTERNS; ++k)
      if (mt_ui_pattern_has(_p, k)) _has[k >> 6] |= 1ull << (k & 63);
}
- (NSRect)cellRect:(int)k { const NSRect r = _c[_grid].r; return NSMakeRect(r.origin.x + 22 + k % 16 * kCellW, r.origin.y + k / 16 * kCellH, kCellW, kCellH); }
/* The pad whose lane cell is at this point, or -1 between them. */
- (int)laneAt:(NSPoint)pt {
   for (int i = 0; i < UI_PAGE; ++i) {
      const CGFloat cx = i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8);
      if (pt.x >= cx - 21 && pt.x < cx + 21) return i;
   }
   return -1;
}
/* A lane: the step's AMP, FILT or LFO trig alone, red as the unit's LED in that TRIG SELECT; its name between the two halves. */
- (void)drawLane:(const Ctl *)c {
   if (_laneSet && c->id == 2) return;   /* two tracks: slide, swing */
   drawText(_laneSet ? c->id ? "SWG" : "SLD" : c->label, NSMakeRect(445, c->r.origin.y + 1, 36, 11), 9, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentCenter);
   const uint64_t m = _laneSet ? mt_ui_track_mask(_p, c->id) : atomic_load_explicit(&[self pat]->mask[c->id], memory_order_relaxed);
   for (int i = 0; i < UI_PAGE; ++i) {
      const int t = [self stepOf:i];
      const CGFloat cx = i < 8 ? 43 + 54 * i : 505 + 54 * (i - 8), a = t >= [self length] ? 0.3 : 1;
      const NSRect cell = NSMakeRect(cx - 21, c->r.origin.y, 42, c->r.size.height);
      if (m >> t & 1) fillRound(cell, 2, C(TRIG, a));
      else strokeRound(NSInsetRect(cell, 0.5, 0.5), 2, 1, C(LINE, a));
   }
}
- (int)cellAt:(NSPoint)pt {
   const NSRect r = _c[_grid].r;
   if (_setup != 2 || !NSPointInRect(pt, r) || pt.x < r.origin.x + 22) return -1;
   return 16 * (int)((pt.y - r.origin.y) / kCellH) + (int)((pt.x - r.origin.x - 22) / kCellW);
}
/* Each cell: lit, the one playing; filled, one with something; outlined in pulses, the one waiting; in blue, the one CPY and PST
 * act on. */
- (void)drawGrid:(const Ctl *)c {
   const int now = [self patNow], next = [self patNext];
   for (int row = 0; row < 8; ++row) {
      const char bank[2] = {(char)('A' + row), 0};
      drawText(bank, NSMakeRect(c->r.origin.x, c->r.origin.y + row * kCellH + 4, 16, 14), 11, NSFontWeightSemibold, C(MUTED, 1), NSTextAlignmentCenter);
   }
   for (int k = 0; k < UI_PATTERNS; ++k) {
      const NSRect cell = NSInsetRect([self cellRect:k], 2, 2);
      const BOOL has = [self has:k];
      if (k == now) fillRound(cell, 4, C(VALUE, 1));
      else if (has) fillRound(cell, 4, C(MUTED, 0.45));
      else strokeRound(cell, 4, 1, C(LINE, 1));
      if (k == next && next != now) strokeRound(NSInsetRect(cell, -1, -1), 5, 2, C(VALUE, [self pulse]));
      if (k == _cursor) strokeRound(NSInsetRect(cell, -1.5, -1.5), 5, 1.5, C(PLUME, 1));
      else if (k == _gridHover && k != now) strokeRound(cell, 4, 1, C(TEXT, 0.7));
      char num[3];
      snprintf(num, sizeof num, "%d", k % 16 + 1);
      drawText(num, NSMakeRect(cell.origin.x, cell.origin.y + 3, cell.size.width, 12), 9, NSFontWeightSemibold,
               k == now ? C(DARK, 1) : has ? C(TEXT, 1) : C(MUTED, 0.7), NSTextAlignmentCenter);
   }
}
- (void)moveCursor:(int)k {
   if (k < 0 || k >= UI_PATTERNS || k == _cursor) return;
   _cursor = k;
   [self tick:nil];
}
/* BANK and NUMBER set: stopped it plays at once, else as PATTERN CHANGE says. The frame goes there too, so CPY copies what was picked.
 * The grid stays open, so the next can be tried at once. Only what differs is set: within a bank no other pattern is asked for
 * on the way. shortcut: across banks the audio thread may see the new bank with the old number for one block; set both at once
 * if that is ever heard. */
- (void)pickPattern:(int)k {
   [self moveCursor:k];
   if ([self base:P_BANK] != k / 16) mt_ui_set(_p, P_BANK, k / 16);
   if ([self base:P_NUMBER] != k % 16) mt_ui_set(_p, P_NUMBER, k % 16);
}
- (void)drawChange:(const Ctl *)c {
   const BOOL on = ([self base:P_PAT_NOW] >= 0.5) == (c->id == 1);
   if (on) fillRound(c->r, 3, C(VALUE, 1));
   else strokeRound(c->r, 3, 1, C(TEXT, 0.9));
   drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y + c->r.size.height / 2 - 6, c->r.size.width, 13), 9, NSFontWeightSemibold,
            on ? C(DARK, 1) : C(TEXT, 1), NSTextAlignmentCenter);
}

- (void)drawTitle:(const Ctl *)c {
   const int n = [self held] ? [self heldLocksInSection:c->section lfo:0] : 0;
   NSColor *color = n ? C(LOCK, 1) : C(TEXT, 1);
   NSRect text = NSMakeRect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 22);
   CGFloat chip = NSMidX(c->r) + 34;
   if (c->section == 0) {   /* the machine: its icon and name, centred together */
      const CGFloat w = 9.3 * strlen(c->label), x = NSMidX(c->r) - (26 + 9 + w) / 2;   /* 9.3: the font's advance at 15 points */
      drawIcon(mt_ui_machine(_p), NSMakePoint(x, c->r.origin.y + 6), color);
      text = NSMakeRect(x + 35, text.origin.y, w + 8, 22);
      chip = x + 35 + w + 9;
   }
   drawText(c->label, text, 15, NSFontWeightSemibold, color, c->section ? NSTextAlignmentCenter : NSTextAlignmentLeft);
   if (c->kind == C_MACHINE) {   /* a button: outlined, with the mark of a list */
      const NSRect box = [self boxOf:c];
      strokeRound(box, 5, 1, C(MUTED, _list >= 0 && _c[_list].kind == C_MACHINE ? 1 : 0.8));
      drawText("\u25be", NSMakeRect(NSMaxX(box) - 18, c->r.origin.y + 6, 14, 18), 12, NSFontWeightRegular, C(MUTED, 1), NSTextAlignmentCenter);
      chip += 24;
   }
   if (n) [self drawChip:n at:NSMakePoint(chip, c->r.origin.y + 7)];
}
- (void)drawChip:(int)n at:(NSPoint)o {
   char t[4];
   snprintf(t, sizeof t, "%d", n);
   const NSRect r = NSMakeRect(o.x, o.y, 16, 15);
   fillRound(r, 4, C(LOCK, 1));
   drawText(t, NSMakeRect(o.x, o.y + 1, 16, 13), 10, NSFontWeightBold, C(DARK, 1), NSTextAlignmentCenter);
}
- (void)drawTab:(const Ctl *)c {
   const BOOL on = c->id == _tab;
   const int n = [self held] ? [self heldLocksInSection:4 lfo:c->id] : 0;
   const NSRect r = NSInsetRect(c->r, 1, 0);
   fillRound(r, 5, on ? C(PANEL, 1) : C(BG, 1));
   strokeRound(r, 5, 1, on ? C(MUTED, 1) : C(LINE, 1));
   drawText(c->label, NSMakeRect(r.origin.x + 4, r.origin.y + (mt_ui_precise_hidden() ? 6 : 2), 40, 16), 12, NSFontWeightSemibold,
            n ? C(LOCK, 1) : on ? C(TEXT, 1) : C(MUTED, 1), NSTextAlignmentCenter);
   char cycle[32];
   [self cycle:c->id text:cycle];
   drawText(cycle, NSMakeRect(r.origin.x + 1, r.origin.y + 16, 43, 11), 7.5, NSFontWeightRegular, C(MUTED, 1), NSTextAlignmentCenter);
   if (n) [self drawChip:n at:NSMakePoint(NSMaxX(r) - 22, r.origin.y + 6)];   /* a held step's locks take the graph's place */
   else [self drawLfo:c->id in:NSMakeRect(NSMaxX(r) - 31, r.origin.y + 6, 26, 16) on:on];
   const NSRect pin = pinRect(c->id);
   NSColor *color = C(_pin == c->id ? PLUME : MUTED, 1);
   strokeRound(NSMakeRect(pin.origin.x + 1.5, pin.origin.y + 1.5, 7, 7), 3.5, 1, color);
   fillRound(NSMakeRect(pin.origin.x + 3.5, pin.origin.y + 3.5, 3, 3), 1.5, color);
}

- (void)drawKnob:(const Ctl *)c context:(CGContextRef)g {
   const int ident = [self paramOf:c];
   if (mt_ui_unused(_p, ident)) {
      CGContextSetAlpha(g, 0.25);
      arc(g, CGPointMake(NSMidX(c->r), c->r.origin.y + 50), 17, 0, 1, 3, C(LINE, 1));
      drawText("-", NSMakeRect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentCenter);
      CGContextSetAlpha(g, 1);
      return;
   }
   const BOOL holding = [self held] != 0, lockable = ident < UI_LOCKS;
   const int lock = [self heldLock:ident];
   const BOOL lit = lock >= 0;
   const int active = holding ? -1 : [self activeLock:ident];
   const double b = [self shown:ident], eff = [self effective:ident shown:b];
   const CGPoint o = CGPointMake(NSMidX(c->r), c->r.origin.y + 50);
   const double r = 17, fb = [self fraction:ident value:b], fe = [self fraction:ident value:eff];
   const double origin = mt_ui_bipolar(_p, ident) ? [self fraction:ident value:64] : 0;

   /* the label: inverted on a locked knob, as the unit's LCD inverts it */
   const char *name = strrchr(_info[ident].name, ' ');
   name = name ? name + 1 : _info[ident].name;
   const NSRect labelBox = NSMakeRect(c->r.origin.x + 4, c->r.origin.y + 4, c->r.size.width - 8, 16);
   if (lit) fillRound(labelBox, 3, C(LOCK, 1));
   else if (active >= 0) strokeRound(labelBox, 3, 1, C(LOCK, 0.9));
   const CGFloat dim = holding && lockable && !lit ? 0.42 : 1;
   drawText(name, NSMakeRect(labelBox.origin.x, labelBox.origin.y + 1, labelBox.size.width, 14), 10, NSFontWeightSemibold,
            lit ? C(DARK, 1) : C(TEXT, dim), NSTextAlignmentCenter);

   CGContextSetAlpha(g, dim);
   arc(g, o, r, 0, 1, 3, C(LINE, 1));
   arc(g, o, r, origin, fb, 3, lit ? C(LOCK, 1) : C(VALUE, 1));
   if (active >= 0) {
      const double fa = [self fraction:ident value:active];
      if (fabs(fa - fb) > 1e-4) arc(g, o, r + 4, fb, fa, 2, C(LOCK, 1));
      dot(g, o, r + 4, fa, 2.5, C(LOCK, 1));
   }
   const double from = active >= 0 ? [self fraction:ident value:active] : fb;
   if (fabs(fe - from) > 1e-4) {
      arc(g, o, r + 7, from, fe, 2, C(MOD, 1));
      dot(g, o, r + 7, fe, 2.5, C(MOD, 1));
   }
   if (lit) dot(g, o, 8, [self fraction:ident value:[self base:ident]], 2, C(VALUE, 0.5));   /* the stored value, which the lock hides */
   const double a = knobAngle(fb);
   CGContextSetStrokeColorWithColor(g, (lit ? C(LOCK, 1) : C(VALUE, 1)).CGColor);
   CGContextSetLineWidth(g, 2.2);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextBeginPath(g);
   CGContextMoveToPoint(g, o.x + 5 * cos(a), o.y + 5 * sin(a));
   CGContextAddLineToPoint(g, o.x + (r - 3) * cos(a), o.y + (r - 3) * sin(a));
   CGContextStrokePath(g);
   CGContextSetAlpha(g, 1);

   char text[CLAP_NAME_SIZE];
   [self valueOf:c text:text];
   char *ratio = strstr(text, " (");   /* a ratio after the value, as ENS's "+7.02 st (3/2)", goes on a second line */
   if (ratio) *ratio++ = 0;
   const BOOL hot = c - _c == _hover;
   if (hot) fillRound([self valueBox:c], 3, C(MUTED, 0.3));
   NSColor *color = lit ? C(LOCK, 1) : hot ? C(VALUE, 1) : C(MUTED, holding && lockable ? 0.6 : 1);
   drawText(text, NSMakeRect(c->r.origin.x, c->r.origin.y + 80, c->r.size.width, 14), 10, NSFontWeightRegular, color, NSTextAlignmentCenter);
   if (ratio && mt_ui_precise(_p, ident)) {   /* the longest, as "≈1/16T −13%", fills what a redraw of the knob covers */
      ratio[strlen(ratio) - 1] = 0;
      drawText(ratio + 1, NSMakeRect(c->r.origin.x - 3, c->r.origin.y + 93, c->r.size.width + 6, 13), 8.5, NSFontWeightRegular, color, NSTextAlignmentCenter);
   } else if (ratio) drawText(ratio, NSMakeRect(c->r.origin.x, c->r.origin.y + 93, c->r.size.width, 14), 10, NSFontWeightRegular, color, NSTextAlignmentCenter);
}

- (void)drawSlider:(const Ctl *)c {
   const int ident = c->id;
   const double b = [self shown:ident], eff = [self effective:ident shown:b];
   char text[CLAP_NAME_SIZE];
   [self valueOf:c text:text];
   char *unit = strstr(text, " (");   /* TRK LV's dB, smaller, before the number */
   if (unit) { *unit = 0; unit += 2; unit[strlen(unit) - 1] = 0; }
   const BOOL hot = c - _c == _hover;
   if (unit) drawText(unit, NSMakeRect(c->r.origin.x + 40, c->r.origin.y + 1, c->r.size.width - 40 - 37, 13), 8.5, NSFontWeightRegular, C(hot ? VALUE : MUTED, 1), NSTextAlignmentRight);
   drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y, 68, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   if (hot) fillRound([self valueBox:c], 3, C(MUTED, 0.3));
   drawText(text, NSMakeRect(c->r.origin.x + 44, c->r.origin.y, c->r.size.width - 44, 14), 10, NSFontWeightRegular, C(hot ? VALUE : TEXT, 1), NSTextAlignmentRight);
   const NSRect t = NSMakeRect(c->r.origin.x, c->r.origin.y + 20, c->r.size.width, 8);
   fillRound(t, 4, C(LINE, 1));
   const CGFloat x = t.origin.x + t.size.width * [self fraction:ident value:b];
   fillRound(NSMakeRect(t.origin.x, t.origin.y, x - t.origin.x, t.size.height), 4, C(VALUE, 0.85));
   fillRound(NSMakeRect(x - 3, t.origin.y - 4, 6, 16), 2, C(VALUE, 1));
   const CGFloat xe = t.origin.x + t.size.width * [self fraction:ident value:eff];
   if (fabs(xe - x) > 0.3) fillRound(NSMakeRect(fmin(x, xe), t.origin.y + 12, fabs(xe - x), 2.5), 1, C(MOD, 1));
}

/* The value a knob or slider writes: what sounds, but while it is dragged or a held
 * step locks it, the value it sets. */
- (double)written:(int)ident {
   const double b = [self shown:ident];
   return [self turning:ident] || [self heldLock:ident] >= 0 ? b : [self effective:ident shown:b];
}
- (void)valueOf:(const Ctl *)c text:(char *)text {
   const int ident = [self paramOf:c];
   text[0] = 0;
   const int by = mt_ui_beside(_p, ident);   /* the host's text has the stored one; here it is as it is written */
   mt_ui_text(_p, ident, [self written:ident], by < 0 ? 0 : [self written:by], text, CLAP_NAME_SIZE);
}
/* What a knob's text also comes from, SPD's MULT or DEP's DEL: a step's lock, or at -1 or without one the kit's. */
- (double)beside:(int)ident step:(int)step {
   const int by = mt_ui_beside(_p, ident), lock = step < 0 || by < 0 ? -1 : [self lockAt:step id:by];
   return lock >= 0 ? lock : by < 0 ? 0 : [self base:by];
}
- (int)multOf:(int)ident step:(int)step { return (int)lrint([self beside:ident step:step]); }   /* a host may leave it between two */
/* An LFO's cycle as its SPD and MULT are written. */
- (void)cycle:(int)l text:(char[32])t {
   mt_ui_cycle(_p, (int)[self written:P_LFO + 8 * l + 5], (int)[self written:P_LFO + 8 * l + 4], t, 32);
}
/* The value's text, hugged: lit under the mouse. */
- (NSRect)valueBox:(const Ctl *)c {
   static CGFloat cw;   /* the monospaced font's advance */
   if (!cw) {
      NSFont *font = mono(10, NSFontWeightRegular);
      if (font) cw = [@"0" sizeWithAttributes:@{NSFontAttributeName: font}].width;
   }
   char t[CLAP_NAME_SIZE];
   [self valueOf:c text:t];
   const char *ratio = strstr(t, " (");
   const size_t n = ratio ? (size_t)(ratio - t) : strlen(t);
   size_t m = 0;
   for (const char *k = ratio ? ratio + 2 : ""; *k; ++k) m += (*k & 0xc0) != 0x80;   /* letters, not bytes: SPD's has signs of three */
   const BOOL small = ratio && mt_ui_precise(_p, [self paramOf:c]);
   const CGFloat tw = cw * (c->kind == C_SLIDER ? n : fmax(n, small ? (m - 1) * 0.85 : m));   /* a precise value's line is smaller, without the bracket */
   if (c->kind == C_SLIDER) return NSMakeRect(NSMaxX(c->r) - tw - 4, c->r.origin.y - 1, tw + 7, 16);
   const CGFloat w = fmin(tw + 8, c->r.size.width + 6);   /* no wider than a redraw of the knob */
   return NSMakeRect(NSMidX(c->r) - w / 2, c->r.origin.y + 79, w, small ? 26 : ratio ? 29 : 16);
}
/* Where the mouse lights the value and a double-click types it: on a knob its whole
 * line, so a value that just got shorter is still under a second click. */
- (NSRect)valueArea:(const Ctl *)c {
   const NSRect b = [self valueBox:c];
   return c->kind == C_SLIDER ? b : NSMakeRect(c->r.origin.x, b.origin.y, c->r.size.width, b.size.height);
}
- (int)valueHit:(NSPoint)pt {
   for (int i = 0; i < _n; ++i)
      if ((_c[i].kind == C_KNOB || _c[i].kind == C_SLIDER) && [self reaches:&_c[i]] && !mt_ui_unused(_p, [self paramOf:&_c[i]])
          && NSPointInRect(pt, [self valueArea:&_c[i]])) return i;
   return -1;
}
- (void)setHover:(int)i {
   if (_field) i = -1;
   if (i == _hover) return;
   if (_hover >= 0) [self setNeedsDisplayInRect:NSInsetRect(_c[_hover].r, -3, -3)];
   if (i >= 0) [self setNeedsDisplayInRect:NSInsetRect(_c[i].r, -3, -3)];
   _hover = i;
}
- (void)hoverAt:(NSEvent *)e {
   const NSPoint pt = [self convertPoint:e.locationInWindow fromView:nil];
   const int i = [self hit:pt];
   [self setHover:i >= 0 && _c[i].kind == C_SIZE ? i : [self valueHit:pt]];
}
- (void)mouseMoved:(NSEvent *)e {
   _scrollTouch = NO;   /* no finger scrolls while the pointer moves: no hold is left on if its end never came */
   if (_pinLoose) [self movePin:[self convertPoint:e.locationInWindow fromView:nil]];
   else if (_list >= 0) {
      const int k = [self listRowAt:[self convertPoint:e.locationInWindow fromView:nil]];
      if (k != _listRow) { _listRow = k; [self setNeedsDisplayInRect:NSInsetRect(_listBox, -6, -6)]; }
   } else [self hoverAt:e];
   const int k = [self cellAt:[self convertPoint:e.locationInWindow fromView:nil]];
   if (k != _gridHover) { _gridHover = k; [self tick:nil]; }
}
- (void)mouseExited:(NSEvent *)e {
   (void)e;
   [self setHover:-1];
   _gridHover = -1;
   if (!_pinLoose) return;
   [self pinTo:-1 dest:0];   /* outside it is over nothing */
   [NSCursor.arrowCursor set];
   self.needsDisplay = YES;
}

/* ---- typing a value ------------------------------------------------------------ */

/* A field over the value, holding its text, selected. While a step is held it types
 * that step's lock, as turning the knob would. */
- (void)openField:(int)i {
   const Ctl *c = &_c[i];
   const int ident = [self paramOf:c];
   char t[CLAP_NAME_SIZE] = "";
   _params->value_to_text(_p, (clap_id)ident, [self turns:ident] ? [self sounding:ident] : [self shown:ident], t, sizeof t);
   char *unit = mt_ui_precise(_p, ident) ? strstr(t, " (") : NULL;
   if (unit) *unit = 0;   /* a precise value typed replaces it, so it has none */
   [self endScroll];
   const unsigned h = [self held];
   _fieldCtl = i;
   _fieldId = ident;
   _fieldSteps = ident < UI_LOCKS ? [self heldSteps] : 0;
   _edited |= h;   /* a key let go while typing is no tap */
   const NSRect box = [self valueBox:c];
   const CGFloat w = fmax(box.size.width + 8, c->kind == C_KNOB ? c->r.size.width : 64);
   NSTextField *f = [NSTextField textFieldWithString:[NSString stringWithUTF8String:t]];
   f.frame = NSMakeRect(c->kind == C_KNOB ? NSMidX(box) - w / 2 : NSMaxX(box) - w, box.origin.y, w, 17);
   f.font = mono(10, NSFontWeightRegular);
   f.alignment = c->kind == C_KNOB ? NSTextAlignmentCenter : NSTextAlignmentRight;
   f.bezeled = f.bordered = NO;
   f.drawsBackground = YES;
   f.backgroundColor = C(DARK, 1);
   f.textColor = C(_fieldSteps ? LOCK : VALUE, 1);
   f.focusRingType = NSFocusRingTypeNone;
   f.cell.usesSingleLineMode = YES;
   f.cell.scrollable = YES;
   f.wantsLayer = YES;
   f.layer.cornerRadius = 3;
   f.layer.borderWidth = 1;
   f.layer.borderColor = C(_fieldSteps ? LOCK : MUTED, 1).CGColor;
   f.delegate = self;
   [self setHover:-1];
   _field = f;
   [self addSubview:f];
   [self.window makeKeyWindow];
   [self.window makeFirstResponder:f];
   if ([f.currentEditor isKindOfClass:NSTextView.class]) ((NSTextView *)f.currentEditor).insertionPointColor = C(VALUE, 1);
}
/* ---- picking a value from a list -------------------------------------------- */

/* The LFOs' TRIG and WAVE: a double-click on the value lists every one, the one shown ticked and where the value was. Drawn here,
 * not a menu: a menu jumps to the line a key starts, and the trigs' keys are letters. */
static const CGFloat kListRow = 18;
- (BOOL)listed:(int)ident { return ident >= P_LFO && ident < P_LEVEL && ((ident - P_LFO) % 8 == 2 || (ident - P_LFO) % 8 == 3); }
- (void)openList:(int)i {
   const Ctl *c = &_c[i];
   _list = i;
   _listId = [self paramOf:c];
   _listSteps = [self heldSteps];
   _edited |= [self held];   /* a key let go while choosing is no tap */
   _listNow = _listRow = (int)lrint([self turns:_listId] ? [self sounding:_listId] : [self shown:_listId]);
   [self endScroll];
   const int n = (int)_info[_listId].max_value + 1;
   const CGFloat y = NSMinY([self valueBox:c]) - _listNow * kListRow;
   _listBox = NSMakeRect(NSMidX(c->r) - 32, fmin(fmax(y, 4), MT_GUI_H - 4 - n * kListRow), 64, n * kListRow);
   [self setHover:-1];
   [self setNeedsDisplayInRect:NSInsetRect(_listBox, -6, -6)];
}
/* SUPER's machines, under the machine's name: _listId -1. */
- (void)openMachines:(int)i {
   const NSRect b = [self boxOf:&_c[i]];
   int n = 0;
   while (mt_ui_machine_name(n)) ++n;
   _list = i;
   _listId = -1;
   _listSteps = 0;
   _listNow = _listRow = mt_ui_machine(_p);
   [self endScroll];
   _listBox = NSMakeRect(NSMidX(b) - 60, NSMaxY(b) + 6, 120, n * kListRow);
   [self setHover:-1];
   [self setNeedsDisplayInRect:NSInsetRect(_listBox, -6, -6)];
   [self setNeedsDisplayInRect:NSInsetRect(_c[i].r, -3, -3)];
}
- (void)closeList {
   if (_list < 0) return;
   [self setNeedsDisplayInRect:NSInsetRect(_c[_list].r, -3, -3)];
   _list = -1;
   [self setNeedsDisplayInRect:NSInsetRect(_listBox, -6, -6)];
}
/* The lit line one up or down, from the value shown when none is; it stops at the ends. */
- (void)listBy:(int)by {
   const int last = (int)(_listBox.size.height / kListRow) - 1;
   _listRow = _listRow < 0 ? _listNow : _listRow + by < 0 ? 0 : _listRow + by > last ? last : _listRow + by;
   [self setNeedsDisplayInRect:NSInsetRect(_listBox, -6, -6)];
}
- (int)listRowAt:(NSPoint)pt { return NSPointInRect(pt, _listBox) ? (int)((pt.y - _listBox.origin.y) / kListRow) : -1; }
/* As a typed value: the held steps' lock, recorded, or the knob's. */
- (void)pick:(int)k {
   [self closeList];
   if (_listId < 0) { if (k != _listNow) mt_ui_set_machine(_p, k); return; }   /* the host brings the editor of the new machine */
   if (_listSteps) [self lock:_listId steps:_listSteps value:k];
   else if ([self turns:_listId]) mt_ui_rec_turn(_p, _listId, k);
   else mt_ui_set(_p, _listId, k);
}
- (void)drawList {
   if (_list < 0 || ![self needsToDrawRect:NSInsetRect(_listBox, -6, -6)]) return;
   const NSRect frame = NSInsetRect(_listBox, -2, -2);
   fillRound(NSOffsetRect(NSInsetRect(frame, -2, -2), 0, 3), 8, C(DARK, 0.7));   /* a shadow, so it reads as on top */
   fillRound(frame, 6, C(PANEL, 1));
   strokeRound(frame, 6, 1, C(MUTED, 1));
   for (int k = 0; k * kListRow < _listBox.size.height; ++k) {
      const NSRect row = NSMakeRect(_listBox.origin.x, _listBox.origin.y + k * kListRow, _listBox.size.width, kListRow);
      if (k == _listRow) fillRound(NSInsetRect(row, 1, 1), 4, C(VALUE, 1));
      NSColor *color = k == _listRow ? C(DARK, 1) : C(TEXT, k == _listNow ? 1 : 0.7);
      char t[CLAP_NAME_SIZE];
      if (_listId < 0) snprintf(t, sizeof t, "%s", mt_ui_machine_name(k));
      else _params->value_to_text(_p, (clap_id)_listId, k, t, sizeof t);
      drawText(t, NSMakeRect(row.origin.x + 8, row.origin.y + 2, row.size.width - 8, 14), 11, NSFontWeightSemibold, color, NSTextAlignmentCenter);
      if (k == _listNow) drawText("\u2713", NSMakeRect(row.origin.x + 4, row.origin.y + 2, 12, 14), 10, NSFontWeightSemibold, color, NSTextAlignmentLeft);
   }
}

/* how: 0 drops the text (Esc); 1 takes it, or beeps and stays open when it reads as no
 * value (Enter, Tab); 2 takes it if it reads (the field left any other way). */
- (void)closeField:(int)how {
   NSTextField *f = _field;
   if (!f) return;
   double v = 0;
   int spd = 0, mult = 0;
   const int step = _fieldSteps ? __builtin_ctzll(_fieldSteps) : -1;
   const char *typed = f.stringValue.UTF8String;
   const BOOL cycle = how && isSpeed(_fieldId) && mt_ui_cycle_from(_p, typed, [self multOf:_fieldId step:step], &spd, &mult);
   if (cycle) v = spd;
   const BOOL ok = cycle || (how && mt_ui_value(_p, _fieldId, typed, [self beside:_fieldId step:step], &v));
   if (how == 1 && !ok) { NSBeep(); [f.currentEditor selectAll:nil]; return; }   /* selectText: would end the editing */
   _field = nil;   /* first: giving up the focus below ends the editing, which calls back here */
   if (ok && _fieldSteps) {
      const int8_t x = (int8_t)lrint([self clampTo:_fieldId value:v]);
      MtPattern *q = [self pat];
      for (int t = 0; t < UI_STEPS; ++t)
         if (_fieldSteps >> t & 1) {
            atomic_store_explicit(&q->lock[t][_fieldId], x, memory_order_relaxed);
            if (cycle && mult != [self multOf:_fieldId step:t]) atomic_store_explicit(&q->lock[t][_fieldId - 1], (int8_t)mult, memory_order_relaxed);
         }
      [self changed:"Lock" param:_fieldId];
   } else if (ok && [self turns:_fieldId]) {
      if (cycle && mult != (int)lrint([self sounding:_fieldId - 1])) mt_ui_rec_turn(_p, _fieldId - 1, mult);
      mt_ui_rec_turn(_p, _fieldId, v);
   } else if (cycle && mult != [self multOf:_fieldId step:-1]) {   /* two parameters in one undo step, as the pin's drop */
      char name[32];
      snprintf(name, sizeof name, "LFO%d MULT and SPD", (_fieldId - P_LFO) / 8 + 1);
      mt_ui_try(_p, _fieldId - 1, mult);
      mt_ui_try(_p, _fieldId, v);
      mt_ui_tried(_p);
      mt_ui_pattern_changed(_p, name);
   } else if (ok) mt_ui_set(_p, _fieldId, v);
   [self.window makeFirstResponder:_keys ? self : nil];
   [f removeFromSuperview];
   [self setNeedsDisplayInRect:NSInsetRect(NSUnionRect(f.frame, _c[_fieldCtl].r), -3, -3)];
   _fieldCtl = -1;
   [self tick:nil];
}
- (BOOL)control:(NSControl *)control textView:(NSTextView *)tv doCommandBySelector:(SEL)sel {
   (void)control; (void)tv;
   if (sel == @selector(cancelOperation:)) [self closeField:0];
   else if (sel == @selector(insertNewline:) || sel == @selector(insertTab:) || sel == @selector(insertBacktab:)) [self closeField:1];
   else return NO;
   return YES;
}
- (void)controlTextDidEndEditing:(NSNotification *)n { (void)n; [self closeField:2]; }

- (BOOL)switchOn:(const Ctl *)c { return c->kind == C_KEYS ? _keys : [self base:c->id] >= 0.5; }
/* What a click on a control presses. A button drawn under its name is its box alone: the name is never part of it (the user,
 * 2026-12-03, for every button to come too). The drawing takes its box from here as well. A knob is its dial's rows alone,
 * the ring a lock adds included: its name and its value line never turn it (the user, 2026-12-04, for every knob to come too). */
- (BOOL)titled:(const Ctl *)c { return c->kind == C_SETUP || c->kind == C_PATTERN || c->kind == C_KEYS || c->kind == C_TRACK || (c->kind == C_SWITCH && c->section != 1); }
- (NSRect)boxOf:(const Ctl *)c {
   if (c->kind == C_MACHINE) {   /* around the icon and the name, as drawTitle centres them, and the list's mark */
      const CGFloat w = 9.3 * strlen(c->label), x = NSMidX(c->r) - (26 + 9 + w) / 2;
      return NSMakeRect(x - 8, c->r.origin.y + 2, 35 + w + 8 + 30, 26);
   }
   if (c->kind == C_KNOB) return NSMakeRect(c->r.origin.x, c->r.origin.y + 50 - kDial, c->r.size.width, 2 * kDial);
   if (![self titled:c]) return c->r;
   return NSMakeRect(c->r.origin.x, c->r.origin.y + 17, c->r.size.width - (c->kind == C_KEYS ? 58 : 0), 24);   /* DEFAULT beside KEYBOARD CAPTURE's */
}
- (void)drawSwitch:(const Ctl *)c {
   const BOOL on = [self switchOn:c], inRow = ![self titled:c];
   const NSRect box = [self boxOf:c];
   if (!inRow) drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y, c->r.size.width, 14), 10, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentLeft);
   const BOOL lit = c->kind == C_KEYS ? [self keysReach] : on, waits = on && !lit;   /* KEYBOARD CAPTURE on while the keys go elsewhere: still plainly on */
   if (lit) fillRound(box, 5, C(VALUE, 1));
   else if (waits) { fillRound(box, 5, C(VALUE, 0.35)); strokeRound(box, 5, 1, C(VALUE, 0.7)); }
   else strokeRound(box, 5, 1, C(MUTED, 0.8));
   const char *t = inRow ? c->label : on ? "ON" : "OFF";
   drawText(t, NSMakeRect(box.origin.x, box.origin.y + (box.size.height - 15) / 2, box.size.width, 15), 11, NSFontWeightSemibold,
            lit ? C(DARK, 1) : waits ? C(VALUE, 1) : C(TEXT, 0.85), NSTextAlignmentCenter);
}
/* DEFAULT is lit while KEYBOARD CAPTURE is not as this instance's editor opens: a click makes it so, in the instance's state. */
- (BOOL)keepable { return _keys != !mt_ui_keys_off(_p); }
- (void)drawKeep:(const Ctl *)c {
   const BOOL can = [self keepable];
   strokeRound(c->r, 5, 1, can ? C(MUTED, 0.8) : C(LINE, 1));
   drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 14), 9, NSFontWeightSemibold, can ? C(TEXT, 0.85) : C(MUTED, 0.55), NSTextAlignmentCenter);
}
/* The window has the keys: Esc is the editor's, and with KEYBOARD CAPTURE its other keys are. */
- (BOOL)focused { return self.window.isKeyWindow; }
- (BOOL)keysReach { return _keys && [self focused] && (_field || self.window.firstResponder == self); }
/* A button's name and, smaller, its key, which is bright while a press would reach it. */
- (void)drawName:(const Ctl *)c key:(const char *)key size:(CGFloat)size color:(NSColor *)color keyColor:(NSColor *)kc {
   const CGFloat w = 0.62 * size * strlen(c->label), gap = size / 3, kw = 4.7, x = NSMidX(c->r) - (w + gap + kw) / 2, y = NSMidY(c->r);   /* 0.62: the font's advance */
   drawText(c->label, NSMakeRect(x, y - 6, w + 2, 13), size, NSFontWeightSemibold, color, NSTextAlignmentLeft);
   drawText(key, NSMakeRect(x + w + gap, y - 5, kw + 2, 12), 7.5, NSFontWeightSemibold, kc, NSTextAlignmentLeft);
}

- (void)drawClear:(const Ctl *)c {
   const BOOL can = [self canClear];
   strokeRound(c->r, 5, 1, can ? C(LOCK, 1) : C(LINE, 1));
   [self drawName:c key:"D" size:9.5 color:can ? C(LOCK, 1) : C(MUTED, 0.55) keyColor:[self keysReach] ? can ? C(LOCK, 1) : C(MUTED, 1) : C(MUTED, 0.4)];
}
- (BOOL)canClear {
   const unsigned h = [self held];
   for (int t = 0; t < UI_PAGE; ++t)
      if ((h >> t & 1) && [self stepPages:[self stepOf:t]]) return YES;
   return NO;
}

/* CPY and PST under a selected trig. A left click only taps the trig, so a selection
 * is a latch, or a key held past a tap. */
- (BOOL)padButtonsShown:(int)step {
   return (_heldLatch >> step & 1) || ((_heldKey >> step & 1) && CACurrentMediaTime() - _downAt[step] >= kTapSeconds);
}
- (BOOL)stepHasContent:(int)step {
   return [self bits:step] || [self stepPages:step];
}
/* The same for a page, above the page buttons: shown while it is selected. */
- (BOOL)copyButtonShown:(const Ctl *)c {
   return c->kind == C_COPY || c->kind == C_PASTE ? [self padButtonsShown:c->id] : c->kind == C_GCOPY || c->kind == C_GPASTE || _pageSel;
}
/* An empty step or page has nothing to copy, so it cannot replace what is on the clipboard. */
- (BOOL)copyButtonEnabled:(const Ctl *)c {
   switch (c->kind) {
   case C_COPY: return [self stepHasContent:[self stepOf:c->id]];
   case C_PASTE: return _ui->clip_full;
   case C_PCOPY: return !mt_ui_page_empty(_p, _page);
   case C_GCOPY: return mt_ui_pattern_has(_p, _cursor);
   case C_GPASTE: return _ui->pat_full;
   default: return _ui->page_full;
   }
}
- (BOOL)flashing:(int)index { return index == _flashCtl && CACurrentMediaTime() - _flashAt < kPressFlash; }
- (void)drawCopyButton:(const Ctl *)c index:(int)index {
   if (![self copyButtonShown:c]) return;
   const BOOL on = [self copyButtonEnabled:c], lit = on && [self flashing:index];
   if (lit) fillRound(c->r, 3, C(VALUE, 1));
   else strokeRound(c->r, 3, 1, on ? C(TEXT, 0.9) : C(LINE, 1));
   drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y + c->r.size.height / 2 - 6, c->r.size.width, 13), 9, NSFontWeightSemibold,
            lit ? C(DARK, 1) : on ? C(TEXT, 1) : C(MUTED, 0.4), NSTextAlignmentCenter);
}
- (void)copyStep:(int)step {
   const MtPattern *q = [self pat];
   _ui->clip_full = 1;
   _ui->clip_bits = (int)[self bits:step];
   _ui->clip_pitch = atomic_load_explicit(&q->pitch[step], memory_order_relaxed);
   for (int c = 0; c < UI_CHORD; ++c) _ui->clip_chord[c] = atomic_load_explicit(&q->chord[step][c], memory_order_relaxed);
   for (int id = 0; id < UI_LOCKS; ++id) _ui->clip_lock[id] = atomic_load_explicit(&q->lock[step][id], memory_order_relaxed);
}
/* Replaces the step: its trigs, pitch, chord and every lock, as the unit's NOTE COPY. */
- (void)pasteStep:(int)step {
   MtPattern *q = [self pat];
   for (int id = 0; id < UI_LOCKS; ++id) atomic_store_explicit(&q->lock[step][id], _ui->clip_lock[id], memory_order_relaxed);
   [self setBits:(unsigned)_ui->clip_bits step:step];
   atomic_store_explicit(&q->pitch[step], (uint8_t)_ui->clip_pitch, memory_order_relaxed);
   for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&q->chord[step][c], _ui->clip_chord[c], memory_order_relaxed);
   mt_ui_pattern_changed(_p, "Paste Step");
}
- (void)setBits:(unsigned)b step:(int)step {
   static const unsigned bit[UI_MASKS] = {1, 2, 4, 8, 0x40};
   MtPattern *q = [self pat];
   for (int m = 0; m < UI_MASKS; ++m)
      if (b & bit[m]) atomic_fetch_or_explicit(&q->mask[m], 1ull << step, memory_order_relaxed);
      else atomic_fetch_and_explicit(&q->mask[m], ~(1ull << step), memory_order_relaxed);
}

/* The LED above a trig. The whole bar is the unit's LED colour (red trig, green
 * trigless). It also says what the unit cannot: its seven cells are the seven
 * data pages, and a page with a lock on this step burns amber. A step with locks
 * pulses, the unit's rapid flash slowed to stay comfortable to look at. */
- (double)pulse { return 0.72 + 0.28 * sin(2 * M_PI * 2.5 * CACurrentMediaTime()); }
- (int)pulseLevel { return (int)lround([self pulse] * 8); }
- (void)drawPad:(const Ctl *)c {
   const int step = [self stepOf:c->id];
   const unsigned bits = [self bits:step], pages = [self stepPages:step];
   const BOOL trig = (bits & 7) == 7;   /* the unit's ALL: red with all three trigs, green with some or none, yellow NOTE OFF */
   const int pitch = bits & 0x47 ? atomic_load_explicit(&[self pat]->pitch[step], memory_order_relaxed) : UI_NO_PITCH;
   const BOOL held = [self held] >> c->id & 1, latched = _heldLatch >> c->id & 1;
   const BOOL playing = [self playing] == step;
   CGContextRef g = NSGraphicsContext.currentContext.CGContext;
   CGContextSaveGState(g);
   if (step >= [self length]) CGContextSetAlpha(g, 0.3);   /* past the pattern's end: kept, not played */
   const CGFloat cx = NSMidX(c->r), top = c->r.origin.y + 8, a = pages ? [self pulseLevel] / 8.0 : 1;
   const unsigned base = bits & 8 ? NOTE_OFF : trig ? TRIG : bits || pages ? TRIGLESS : LINE;
   for (int i = 0; i < 7; ++i) {
      const NSRect cell = NSMakeRect(cx - 21 + i * 6, top, 5, 9);
      const BOOL locked = pages >> i & 1;
      fillRound(cell, 1.2, locked ? C(LOCK, a) : C(base, base == LINE ? 1 : a));
   }
   if (playing) fillRound(NSMakeRect(cx - 21, top + 11, 41, 2), 1, C(VALUE, 1));

   const NSRect pad = NSMakeRect(cx - 21, c->r.origin.y + 28, 42, 42);
   [(held ? C(LOCK, 0.2) : C(PANEL, 1)) setFill];
   [[NSBezierPath bezierPathWithOvalInRect:pad] fill];
   [(held ? C(LOCK, 1) : playing ? C(VALUE, 1) : C(LINE, 1)) setStroke];
   NSBezierPath *ring = [NSBezierPath bezierPathWithOvalInRect:NSInsetRect(pad, 1, 1)];
   ring.lineWidth = held || playing ? 2 : 1;
   if (latched) { const CGFloat dash[2] = {4, 3}; [ring setLineDash:dash count:2 phase:0]; }
   [ring stroke];
   drawText(c->label, NSMakeRect(pad.origin.x, pad.origin.y + (pitch == UI_NO_PITCH ? 12 : 7), pad.size.width, 18), 14, NSFontWeightSemibold,
            held ? C(LOCK, 1) : [self keysReach] ? C(TEXT, 1) : C(MUTED, 1), NSTextAlignmentCenter);
   if (pitch != UI_NO_PITCH) {   /* the step's note, under its key */
      static const char *const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
      char t[12];
      int chord = 0;
      while (chord < UI_CHORD && atomic_load_explicit(&[self pat]->chord[step][chord], memory_order_relaxed) != UI_NO_PITCH) ++chord;
      snprintf(t, sizeof t, chord ? "%s%d+%d" : "%s%d", names[pitch % 12], pitch / 12 - 1, chord);   /* +2: a chord's two more notes */
      drawText(t, NSMakeRect(pad.origin.x, pad.origin.y + 24, pad.size.width, 12), 9, NSFontWeightMedium, C(MUTED, 1), NSTextAlignmentCenter);
   }
   const int note = [self noteLevel:step];
   if (note) fillRound(NSMakeRect(cx - 21, c->r.origin.y + 75, 42, 3), 1.5, C(NOTE, note / 16.0));
   CGContextRestoreGState(g);
}

/* SCALE: LEN, the speed, and the four pages. A page button shows that page on the pads
 * (filled), is lit while the pattern reaches it, and while the playhead is on that page
 * is outlined white with a tick where it is. A page the pattern does not reach yet extends it. */
- (void)drawScale:(const Ctl *)c {
   char t[16];
   if (c->kind == C_PAGE) {
      const int play = [self playing];
      const BOOL shown = c->id == _page, used = c->id <= [self lastPage], here = play >= 0 && play / UI_PAGE == c->id;
      if (shown) fillRound(c->r, 5, C(_pageSel ? LOCK : VALUE, 1));
      else strokeRound(c->r, 5, 1, here ? C(VALUE, 0.9) : used ? C(MUTED, 0.8) : C(LINE, 1));
      drawText(c->label, NSMakeRect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 15), 11, NSFontWeightSemibold,
               shown ? C(DARK, 1) : used ? C(TEXT, 0.85) : C(MUTED, 0.5), NSTextAlignmentCenter);
      if (here)
         fillRound(NSMakeRect(c->r.origin.x + 3 + (c->r.size.width - 10) * (play % UI_PAGE) / 15.0, NSMaxY(c->r) - 5, 4, 2), 1,
                   shown ? C(DARK, 1) : C(VALUE, 1));
      return;
   }
   if (c->kind == C_LEN) snprintf(t, sizeof t, "LEN %d", [self length]);
   else snprintf(t, sizeof t, "%s", kSpeed[atomic_load_explicit(&[self pat]->speed, memory_order_relaxed) & 3]);
   strokeRound(c->r, 5, 1, C(MUTED, 0.8));
   drawText(t, NSMakeRect(c->r.origin.x, c->r.origin.y + 5, c->r.size.width, 15), 11, NSFontWeightSemibold, C(TEXT, 0.85), NSTextAlignmentCenter);
}
/* Barely there, until the pointer is on it. A press opens a menu of sizes. */
static int percent(double width) { return (int)lround(100 * width / MT_GUI_W); }
- (BOOL)sizeIsDefault { return percent(self.frame.size.width) == percent(defaultWidth); }   /* to the percent: a host may round the size */
- (void)drawSize:(const Ctl *)c {
   char t[32] = "DEFAULT SIZE";
   const BOOL hot = c - _c == _hover;
   if (![self sizeIsDefault]) snprintf(t, sizeof t, "SIZE %d%%", percent(self.frame.size.width));
   drawText(t, NSOffsetRect(c->r, 0, 2), 9, NSFontWeightRegular, C(hot ? TEXT : MUTED, hot ? 0.85 : 0.3), NSTextAlignmentLeft);
}
/* The size's menu. A size resizes this window; the last line makes the present one the default. */
- (void)openSizes:(const Ctl *)c {
   static const int sizes[5] = {50, 75, 100, 125, 150};
   MTEditorView *me = self;   /* the host may destroy the editor while the menu is open */
   [self closeField:2];
   [self endScroll];
   [self letKeysGo];   /* a key released while a menu is open never arrives */
   const int now = percent(self.frame.size.width);
   const NSSize room = self.window.screen.visibleFrame.size, full = self.window.frame.size, view = self.frame.size;
   NSMenu *menu = [NSMenu new];
   menu.autoenablesItems = NO;
   for (int k = 0; k < 5; ++k) {
      NSMenuItem *m = [menu addItemWithTitle:[NSString stringWithFormat:@"%d%%", sizes[k]] action:@selector(pickSize:) keyEquivalent:@""];
      m.target = self;
      m.tag = sizes[k];
      m.state = sizes[k] == now ? NSControlStateValueOn : NSControlStateValueOff;
      m.enabled = !self.window.screen || sizes[k] == now || (MT_GUI_W * sizes[k] / 100 + full.width - view.width <= room.width
                                                             && MT_GUI_H * sizes[k] / 100 + full.height - view.height <= room.height);
   }
   [menu addItem:NSMenuItem.separatorItem];
   NSMenuItem *d = [menu addItemWithTitle:[NSString stringWithFormat:@"Set %d%% as Default Size", now] action:@selector(setDefaultSize:) keyEquivalent:@""];
   d.target = self;
   d.enabled = ![self sizeIsDefault];
   [menu addItem:NSMenuItem.separatorItem];
   NSMenuItem *h = [menu addItemWithTitle:@"Hide Precise Values" action:@selector(hidePrecise:) keyEquivalent:@""];
   h.target = self;
   h.state = mt_ui_precise_hidden() ? NSControlStateValueOn : NSControlStateValueOff;
   if (_track >= 0) {   /* the unit's memory, as files of its SysEx dumps */
      [menu addItem:NSMenuItem.separatorItem];
      [menu addItemWithTitle:@"Import SysEx…" action:@selector(importSysex:) keyEquivalent:@""].target = self;
      [menu addItemWithTitle:@"Export Kit as SysEx…" action:@selector(exportKit:) keyEquivalent:@""].target = self;
      [menu addItemWithTitle:@"Export Pattern as SysEx…" action:@selector(exportPattern:) keyEquivalent:@""].target = self;
      [menu addItem:NSMenuItem.separatorItem];
      [menu addItemWithTitle:[NSString stringWithFormat:@"Load Kit… (playing kit %d)", mt_ui_kit(_p) + 1] action:@selector(askKit:) keyEquivalent:@""].target = self;
      NSMenuItem *save = [menu addItemWithTitle:@"Save Kit As…" action:@selector(askKit:) keyEquivalent:@""];
      save.target = self;
      save.tag = 1;
   }
   _menu = menu;
   [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(NSMinX(c->r), NSMaxY(c->r) + 2) inView:self];
   me->_menu = nil;
   [me setHover:-1];   /* the pointer is where the menu was */
}
/* A file of the unit's SysEx dumps into its memory. NO if it held none that could be taken. The editor is made anew
   soon after a kit was loaded, so nothing of this one is touched after the call. */
- (BOOL)importSysexData:(NSData *)d {
   return d.length && mt_ui_sysex_import(_p, d.bytes, d.length) > 0;
}
- (NSData *)kitSysex {
   uint8_t msg[MT_UI_SYSEX];
   const int n = mt_ui_sysex_kit(_p, msg);
   return n > 0 ? [NSData dataWithBytes:msg length:(NSUInteger)n] : nil;
}
- (NSData *)patternSysex {
   uint8_t msg[MT_UI_SYSEX];
   const int n = mt_ui_sysex_pattern(_p, msg);
   return n > 0 ? [NSData dataWithBytes:msg length:(NSUInteger)n] : nil;
}
- (void)importSysex:(NSMenuItem *)m {
   (void)m;
   NSOpenPanel *panel = [NSOpenPanel openPanel];
   MTEditorView *me = self;   /* the host may destroy the editor while the panel is open: then its plug-in may be gone too */
   panel.message = @"A SysEx file from the unit: kits and patterns";
   if ([panel runModal] != NSModalResponseOK || !me.superview) return;
   NSData *d = [NSData dataWithContentsOfURL:panel.URL];
   if (![me importSysexData:d]) NSBeep();
}
- (void)exportKit:(NSMenuItem *)m {
   (void)m;
   NSSavePanel *panel = [NSSavePanel savePanel];
   MTEditorView *me = self;
   panel.nameFieldStringValue = @"kit.syx";
   if ([panel runModal] != NSModalResponseOK || !me.superview) return;
   if (![[me kitSysex] writeToURL:panel.URL atomically:YES]) NSBeep();
}
/* The kit memory by number, 1 to 128 as the unit counts them. */
- (BOOL)loadKitNumber:(int)n { return mt_ui_kit_load(_p, n - 1); }
- (BOOL)saveKitNumber:(int)n { return mt_ui_kit_save(_p, n - 1); }
- (void)askKit:(NSMenuItem *)m {
   const BOOL save = m.tag == 1;
   MTEditorView *me = self;
   NSAlert *ask = [NSAlert new];
   ask.messageText = save ? @"Save the kit being played as kit number" : @"Load kit number";
   ask.informativeText = save ? @"1 to 128. What that kit held is replaced." : @"1 to 128. What was changed in the kit being played and not saved is lost.";
   NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 80, 22)];
   field.integerValue = mt_ui_kit(_p) + 1;
   ask.accessoryView = field;
   [ask addButtonWithTitle:save ? @"Save" : @"Load"];
   [ask addButtonWithTitle:@"Cancel"];
   ask.window.initialFirstResponder = field;
   if ([ask runModal] != NSAlertFirstButtonReturn || !me.superview) return;
   const int n = (int)field.integerValue;
   if (!(save ? [me saveKitNumber:n] : [me loadKitNumber:n])) NSBeep();   /* no such number, or nothing was put there */
}
- (void)exportPattern:(NSMenuItem *)m {
   (void)m;
   NSSavePanel *panel = [NSSavePanel savePanel];
   MTEditorView *me = self;
   panel.nameFieldStringValue = @"pattern.syx";
   if ([panel runModal] != NSModalResponseOK || !me.superview) return;
   if (![[me patternSysex] writeToURL:panel.URL atomically:YES]) NSBeep();
}
/* A larger window is moved as far as it takes to be on its screen, its title bar first. */
- (void)pickSize:(NSMenuItem *)m {
   NSWindow *w = self.window;
   if (!w) return;
   if (!mt_ui_resize(_p, (int)m.tag)) { NSBeep(); return; }
   if (!w.screen) return;
   const NSRect f = w.frame, v = w.screen.visibleFrame;
   const NSPoint o = {fmax(fmin(NSMinX(f), NSMaxX(v) - f.size.width), NSMinX(v)), fmin(fmax(NSMinY(f), NSMinY(v)), NSMaxY(v) - f.size.height)};
   if (!NSEqualPoints(o, f.origin)) [w setFrameOrigin:o];
}
- (void)setDefaultSize:(NSMenuItem *)m {
   (void)m;
   [self save:S_WIDTH value:(unsigned)lround(self.frame.size.width)];
}
/* Every instance's, at once in this process and a moment later in others. */
- (void)hidePrecise:(NSMenuItem *)m {
   (void)m;
   [self save:S_HIDE value:!mt_ui_precise_hidden()];
}
- (void)save:(int)which value:(unsigned)v {
   if (!saveSetting(which, v)) {
      logLine(@"could not save the settings in ~/Library/" SETTINGS);
      NSBeep();
   }
   mt_gui_read_settings();
}
/* REC is red while armed and flashes while it records, as the unit's LED; ERASE is there only then. */
- (BOOL)recLit { return [self recording] && !([self playing] & 2); }
- (void)drawRec:(const Ctl *)c {
   const BOOL erase = c->kind == C_ERASE, on = [self armed];
   const BOOL lit = erase ? on && atomic_load_explicit(&_ui->erase, memory_order_relaxed) : [self recLit];
   NSColor *color = on ? C(TRIG, 1) : erase ? C(LINE, 1) : C(MUTED, 0.8);
   if (lit) fillRound(c->r, 3, color);
   else strokeRound(c->r, 3, 1, color);
   NSColor *name = lit ? C(DARK, 1) : on ? C(TRIG, 1) : erase ? C(MUTED, 0.4) : C(TEXT, 0.85);
   [self drawName:c key:erase ? "S" : "A" size:9 color:name keyColor:lit ? C(DARK, 1) : [self keysReach] && (on || !erase) ? on ? name : C(MUTED, 1) : C(MUTED, 0.4)];
}
/* The pads show another page: what was held on this one is let go. */
- (void)showPage:(int)k {
   if (k == _page) return;
   _page = k;
   _heldKey = _heldLatch = 0;
   if (_dragId >= 0) [self endDrag];
   [self endScroll];
   self.needsDisplay = YES;
}
/* A right-click on a page shows and selects it, and lets it go when it is. One past the end is not there to copy to. */
- (void)selectPage:(int)k {
   if (k > [self lastPage]) return;
   _pageSel = !(_pageSel && k == _page);
   [self showPage:k];
}
/* Opens setup window w (0 VEL, 1 KEY), or closes it at -1. A twist in the old one ends. */
- (void)showSetup:(int)w {
   if (w == _setup) return;
   if (_dragId >= 0) [self endDrag];
   _dragCtl = -1;
   [self endScroll];
   [self.window invalidateCursorRectsForView:self];
   if (_setup >= 0) [self setNeedsDisplayInRect:NSInsetRect([self setupRect:_setup], -6, -6)];
   _setup = w;
   if (w == 2) {   /* the grid starts on the pattern playing */
      _cursor = [self patNow];
      _gridHover = -1;
      _hasAt = 0;
      [self followPatterns];
   }
   if (w >= 0) {
      [self setNeedsDisplayInRect:NSInsetRect([self setupRect:w], -6, -6)];
      for (int i = 0; i < _n; ++i)
         if (_c[i].section == S_VEL + w) _sig[i] = [self signature:&_c[i]];
   }
}
/* A MIDI note's line under its step: 16 at the note, fading to 0. */
- (int)noteLevel:(int)step {
   const double t = (CACurrentMediaTime() - _noteAt[step]) / kNoteFade;
   return t >= 1 ? 0 : (int)ceil((1 - t) * (1 - t) * 16);
}

/* ---- refresh: at the display rate, redrawing only what changed --------------------- */

static uint64_t mix(uint64_t h, double x) {
   uint64_t u;
   memcpy(&u, &x, sizeof u);
   return (h ^ u) * 0x100000001b3ULL;
}

static uint64_t mixText(uint64_t h, const char *t) {
   for (; *t; ++t) h = (h ^ (unsigned char)*t) * 0x100000001b3ULL;
   return h;
}

/* ---- the LFO graphs ------------------------------------------------------------------ */

/* An LFO wave at x (0..1 of its cycle), in units of full scale: mt_wave's shapes. EXP
 * falls by e^-4 a cycle at any speed; RND is eight held steps at half scale. */
static double lfoShape(int wave, double x, const int8_t *rnd) {
   switch (wave) {
   case 0: return x <= 0.25 ? 4 * x : x > 0.75 ? 4 * x - 4 : 2 - 4 * x;
   case 1: return -lfoShape(0, x, rnd);
   case 3: return 1 - 2 * x;
   case 4: return x < 0.5 ? 1 : -1;
   case 5: return x < 0.5 ? -1 : 1;
   case 6: return exp(-4 * x);
   case 7: return -exp(-4 * x);
   case 8: return x < 0.5 ? 2 * x : 0;
   case 9: return x < 0.5 ? -2 * x : 0;
   case 10: return rnd[(int)fmin(x * 8, 7)] / 128.0;
   default: return 2 * x - 1;
   }
}
/* An LFO's speed in cycles a second, and how fast that is for its graph: 0 slow enough to
 * follow the dot, rising to 1 from 4 to 12 cycles a second. At 60 frames a second a faster
 * dot lands anywhere on the wave from one frame to the next and only flickers, so the dot
 * fades out and the whole wave turns pink instead. */
- (double)lfoHz:(int)l { return atomic_load_explicit(&_ui->lfo_inc[l], memory_order_relaxed) / 8388608.0 * 44100 / 384; }
/* Once a frame: each graph's speed eases toward its LFO's (a fade of about a quarter of a
 * second), the dot's last move is noted, and RND's steps are read while they can be followed. */
- (void)followLfos {
   const NSTimeInterval now = CACurrentMediaTime(), dt = fmin(now - _lfoTick, 0.1);
   _lfoTick = now;
   for (int l = 0; l < 3; ++l) {
      const double target = fmin(fmax(([self lfoHz:l] - 4) / 8, 0), 1);
      _fast[l] += (target - _fast[l]) * (1 - exp(-dt / 0.08));
      if (fabs(target - _fast[l]) < 0.02) _fast[l] = target;
      const int32_t pos = atomic_load_explicit(&_ui->lfo_pos[l], memory_order_relaxed);
      if (pos != _seenPos[l]) { _seenPos[l] = pos; _movedAt[l] = now; }
      if (_fast[l] < 0.5)
         for (int k = 0; k < 8; ++k) _rnd[l][k] = atomic_load_explicit(&_ui->lfo_rnd[l][k], memory_order_relaxed);
   }
}
/* The dot's plume: full while it moves, gone 0.3 s after it stops. */
- (double)lfoTrail:(int)l { return fmax(0, 1 - (CACurrentMediaTime() - _movedAt[l]) / 0.3); }
- (uint64_t)lfoSignature:(int)l {
   const int wave = atomic_load_explicit(&_ui->lfo_wave[l], memory_order_relaxed);
   uint64_t h = mix(mix(0, wave), atomic_load_explicit(&_ui->lfo_depth[l], memory_order_relaxed) == 0);
   h = mix(h, floor(_fast[l] * 32));
   if (_fast[l] < 1)
      h = mix(mix(h, floor(atomic_load_explicit(&_ui->lfo_pos[l], memory_order_relaxed) / 8388608.0 * 104)), floor([self lfoTrail:l] * 16));
   if (wave == 10)
      for (int k = 0; k < 8; ++k) h = mix(h, _rnd[l][k]);
   if ([self lfoHolds:l]) {
      const int n = atomic_load_explicit(&_ui->lfo_holds, memory_order_relaxed);
      h = mix(h, n);
      for (int i = 0; i < n; ++i)
         h = mix(mix(h, floor(atomic_load_explicit(&_ui->lfo_hold_pos[l][i], memory_order_relaxed) / 8388608.0 * 104)),
                 atomic_load_explicit(&_ui->lfo_hold_val[l][i], memory_order_relaxed) >> 16);
   }
   return h;
}
/* HOLD: the LFO runs on unheard, and what it sends is what its last trig sampled. */
- (BOOL)lfoHolds:(int)l { return atomic_load_explicit(&_ui->lfo_mode[l], memory_order_relaxed) == 2; }
/* The wave over one cycle, drawn from its shape so it stays clean at any speed, on a zero
 * line, with a dot where the LFO is now trailing a comet's plume. Fast, the dot and plume
 * fade out while the wave turns pink and glows. In HOLD the dot stays where the trig sampled
 * the LFO, at any speed, and a faint ring runs on where the next trig would sample it; POLY
 * has a dot for each voice holding a key, the older ones smaller, the newest on top. */
- (void)drawLfo:(int)l in:(NSRect)g on:(BOOL)on {
   CGContextRef ctx = NSGraphicsContext.currentContext.CGContext;
   const int wave = atomic_load_explicit(&_ui->lfo_wave[l], memory_order_relaxed);
   const double fast = _fast[l], x0 = g.origin.x, w = g.size.width, mid = NSMidY(g), half = g.size.height / 2 - 1.5;
   const int8_t *rnd = _rnd[l];
   CGPoint (^at)(double) = ^(double x) { return CGPointMake(x0 + x * w, mid - lfoShape(wave, x, rnd) * half); };
   const double alpha = atomic_load_explicit(&_ui->lfo_depth[l], memory_order_relaxed) == 0 ? 0.4 : 1;   /* DPTH 0: it moves nothing */
   CGContextSaveGState(ctx);
   CGContextSetAlpha(ctx, alpha);
   CGContextSetLineWidth(ctx, 1);
   CGContextSetStrokeColorWithColor(ctx, C(MUTED, 0.5).CGColor);
   CGContextMoveToPoint(ctx, x0, mid);
   CGContextAddLineToPoint(ctx, NSMaxX(g), mid);
   CGContextStrokePath(ctx);
   CGMutablePathRef path = CGPathCreateMutable();
   enum { N = 104 };
   for (int i = 0; i <= N; ++i) {
      const CGPoint p = at(fmin((double)i / N, 0.9999));
      if (i) CGPathAddLineToPoint(path, NULL, p.x, p.y); else CGPathMoveToPoint(path, NULL, p.x, p.y);
   }
   CGContextSetLineJoin(ctx, kCGLineJoinRound);
   CGContextSetLineCap(ctx, kCGLineCapRound);
   if (fast > 0) {
      CGContextAddPath(ctx, path);
      CGContextSetLineWidth(ctx, 3.5);
      CGContextSetStrokeColorWithColor(ctx, C(FAST, 0.3 * fast).CGColor);
      CGContextStrokePath(ctx);
   }
   CGContextAddPath(ctx, path);
   CGContextSetLineWidth(ctx, 1.5);
   CGContextSetStrokeColorWithColor(ctx, [C(on ? VALUE : TEXT, 1) blendedColorWithFraction:fast ofColor:C(FAST, 1)].CGColor);
   CGContextStrokePath(ctx);
   CGPathRelease(path);
   const BOOL hold = [self lfoHolds:l];
   if (fast < 1 && hold) {
      const CGPoint p = at(fmin(atomic_load_explicit(&_ui->lfo_pos[l], memory_order_relaxed) / 8388608.0, 0.9999));
      CGContextSetAlpha(ctx, alpha * (1 - fast));
      CGContextSetLineWidth(ctx, 1);
      CGContextSetStrokeColorWithColor(ctx, C(MUTED, 1).CGColor);
      CGContextStrokeEllipseInRect(ctx, CGRectMake(p.x - 2.5, p.y - 2.5, 5, 5));
   }
   if (hold) {
      CGContextSetAlpha(ctx, alpha);
      for (int i = atomic_load_explicit(&_ui->lfo_holds, memory_order_relaxed) - 1; i >= 0; --i) {
         const int32_t pos = atomic_load_explicit(&_ui->lfo_hold_pos[l][i], memory_order_relaxed);
         if (pos < 0) continue;   /* no trig yet: it sends 0 */
         const double r = i ? 1.75 : 2.5, y = atomic_load_explicit(&_ui->lfo_hold_val[l][i], memory_order_relaxed) / 8388608.0;
         const CGPoint p = CGPointMake(x0 + fmin(pos / 8388608.0, 0.9999) * w, mid - y * half);
         CGContextSetFillColorWithColor(ctx, C(on ? PANEL : BG, 1).CGColor);
         CGContextFillEllipseInRect(ctx, CGRectMake(p.x - r - 1.25, p.y - r - 1.25, 2 * r + 2.5, 2 * r + 2.5));
         CGContextSetFillColorWithColor(ctx, C(VALUE, 1).CGColor);
         CGContextFillEllipseInRect(ctx, CGRectMake(p.x - r, p.y - r, 2 * r, 2 * r));
      }
   }
   if (fast < 1 && !hold) {
      const double x = fmin(atomic_load_explicit(&_ui->lfo_pos[l], memory_order_relaxed) / 8388608.0, 0.9999);
      const double trail = [self lfoTrail:l], tail = fmin(fmax(0.1 + [self lfoHz:l] * 0.12, 0.1), 0.45);
      const CGPoint p = at(x);
      CGContextSetAlpha(ctx, alpha * (1 - fast));
      CGContextSetFillColorWithColor(ctx, C(on ? PANEL : BG, 1).CGColor);   /* a ring of the tab's own colour sets the dot off the wave */
      CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 3.75, p.y - 3.75, 7.5, 7.5));
      if (trail > 0) {   /* the plume: strokes from ever nearer the dot, ever wider, adding up to a fading, widening tail */
         enum { K = 12, S = 36 };
         CGPoint q[S + 1];
         double qx[S + 1];
         for (int j = 0; j <= S; ++j) {
            qx[j] = x - tail * (1 - (double)j / S);
            if (qx[j] < 0) qx[j] += 1;
            q[j] = at(qx[j]);
         }
         for (int i = 0; i < K; ++i) {
            CGContextBeginPath(ctx);
            for (int j = i * S / K; j <= S; ++j)
               if (j == i * S / K || qx[j] < qx[j - 1]) CGContextMoveToPoint(ctx, q[j].x, q[j].y);   /* the cycle wraps */
               else CGContextAddLineToPoint(ctx, q[j].x, q[j].y);
            CGContextSetLineWidth(ctx, 1 + 3.5 * i / K);
            CGContextSetStrokeColorWithColor(ctx, C(PLUME, 0.16 * trail).CGColor);
            CGContextStrokePath(ctx);
         }
      }
      CGContextSetFillColorWithColor(ctx, C(VALUE, 1).CGColor);
      CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 2.5, p.y - 2.5, 5, 5));
   }
   CGContextRestoreGState(ctx);
}
- (uint64_t)signature:(const Ctl *)c {
   uint64_t h = 0xcbf29ce484222325ULL ^ (uint64_t)c->kind;
   switch (c->kind) {
   case C_TITLE: return mix(h, [self held] ? [self heldLocksInSection:c->section lfo:0] : 0);
   case C_MACHINE: return mix(mix(h, [self held] ? [self heldLocksInSection:c->section lfo:0] : 0), _list >= 0 && _c[_list].kind == C_MACHINE);
   case C_TRACK: return mix(h, c->id == _track);
   case C_TAB: {
      char t[32];
      [self cycle:c->id text:t];
      return mixText(mix(mix(mix(h, c->id == _tab), [self held] ? [self heldLocksInSection:4 lfo:c->id] : 0), [self lfoSignature:c->id]), t);
   }
   case C_KNOB: case C_SLIDER: {
      const int ident = [self paramOf:c];
      const double b = [self shown:ident];
      h = mix(mix(mix(mix(h, ident), b), [self base:ident]), [self effective:ident shown:b]);
      h = mix(mix(h, [self heldLock:ident]), [self activeLock:ident]);
      if ((ident >= P_LFO && ident < P_LEVEL && (ident - P_LFO) % 8 == 1) || (ident >= P_ASSIGN && (ident - P_ASSIGN) % 3 == 1))
         h = mix(h, [self base:ident - 1]);   /* DEST's name comes from its PAGE */
      if (mt_ui_precise(_p, ident)) {   /* it also comes from the host's tempo and bar, SPD's from its MULT, DEP's from DEL, WDTH's from BASE and a switch, DPTH's from DEST and so on; or it is hidden */
         char t[CLAP_NAME_SIZE];
         [self valueOf:c text:t];
         h = mixText(h, t);
      }
      return mix(mix(h, [self held] != 0), [self turning:ident]);
   }
   case C_SWITCH: return mix(h, [self switchOn:c]);
   case C_KEYS: return mix(mix(h, _keys), [self keysReach]);
   case C_KEEP: return mix(h, [self keepable]);
   case C_SETUP: return mix(h, _setup == c->id);
   case C_PATTERN: return mix(mix(mix(h, _setup == 2), [self patNow]), [self patNext]);
   case C_PCHANGE: return mix(h, [self base:P_PAT_NOW] >= 0.5);
   case C_LANE: return mix(mix(mix(mix(h, (double)((_laneSet ? mt_ui_track_mask(_p, c->id) : atomic_load_explicit(&[self pat]->mask[c->id], memory_order_relaxed)) >> (16 * _page) & 0xffff)), _page), [self length]), _laneSet);
   case C_LANES: return mix(h, _laneSet);
   case C_GRID: {
      const int next = [self patNext];
      h = mix(mix(mix(mix(mix(h, [self patNow]), next), _cursor), _gridHover), next != [self patNow] ? [self pulseLevel] : 0);
      for (int w = 0; w < 4; ++w) h = mix(h, (double)(uint32_t)(_has[w >> 1] >> (32 * (w & 1))));   /* whole in a double */
      return h;
   }
   case C_CLEAR: return mix(mix(h, [self canClear]), [self keysReach]);
   case C_COPY: case C_PASTE: case C_PCOPY: case C_PPASTE: case C_PLOCKS: case C_GCOPY: case C_GPASTE: {
      const BOOL shown = [self copyButtonShown:c];
      return mix(mix(h, shown), shown ? [self copyButtonEnabled:c] * 2 + [self flashing:(int)(c - _c)] : 0);
   }
   case C_REC: return mix(mix(mix(h, [self armed]), [self recLit]), [self keysReach]);
   case C_ERASE: return mix(mix(mix(h, [self armed]), atomic_load_explicit(&_ui->erase, memory_order_relaxed)), [self keysReach]);
   case C_SIZE: return mix(mix(h, [self sizeIsDefault]), percent(self.frame.size.width));
   case C_LEN: return mix(h, [self length]);
   case C_SPEED: return mix(h, atomic_load_explicit(&[self pat]->speed, memory_order_relaxed));
   case C_PAGE: {
      const int play = [self playing];
      return mix(mix(mix(mix(h, c->id == _page), _pageSel), c->id <= [self lastPage]), play >= 0 && play / UI_PAGE == c->id ? play : -1);
   }
   default: {
      const int t = [self stepOf:c->id];
      const unsigned pages = [self stepPages:t];
      h = mix(mix(mix(mix(mix(h, t), [self bits:t]), atomic_load_explicit(&[self pat]->pitch[t], memory_order_relaxed)), atomic_load_explicit(&[self pat]->chord[t][0], memory_order_relaxed)), pages);
      for (int c = 1; c < UI_CHORD; ++c) h = mix(h, atomic_load_explicit(&[self pat]->chord[t][c], memory_order_relaxed));
      h = mix(mix(h, [self held] >> c->id & 1), _heldLatch >> c->id & 1);
      h = mix(mix(mix(h, [self playing] == t), [self keysReach]), t >= [self length]);
      return mix(mix(h, pages ? [self pulseLevel] : 0), [self noteLevel:t]);
   }
   }
}
- (void)tick:(id)sender {
   (void)sender;
   if (_scrollId >= 0 && CACurrentMediaTime() > _scrollUntil && !(_scrollRec && _scrollTouch)) [self endScroll];
   if (_resizedAt && CACurrentMediaTime() > _resizedAt + kResizePause) [self sizeSettled];
   if (_redrawAt && CACurrentMediaTime() > _redrawAt) { _redrawAt = 0; self.needsDisplay = YES; }
   if (CACurrentMediaTime() > _settingsAt) { _settingsAt = CACurrentMediaTime() + kSettingsPause; followSettings(); }
   [self checkHolds];
   if (![self armed]) _erasing = 0;
   if ([self focused] != _focus) { _focus = !_focus; self.needsDisplay = YES; }   /* its frame */
   if (_page > [self lastPage]) [self showPage:0];   /* the pattern got shorter: back to the first page, as the unit goes */
   const uint32_t keys = atomic_load_explicit(&_ui->keys_count, memory_order_acquire);
   if (keys - _keySeen > 8) _keySeen = keys - 8;   /* more than the ring holds: the newest */
   for (; _keySeen != keys; ++_keySeen) {
      const uint32_t k = atomic_load_explicit(&_ui->keys_in[_keySeen % 8], memory_order_relaxed);
      if ([self held]) [self noteSteps:[self heldSteps] key:(int)(k & 0x7f) chord:(k >> 8) != 0];
   }
   for (int t = 0; t < UI_STEPS; ++t) {
      const uint32_t n = atomic_load_explicit(&_ui->notes[t], memory_order_relaxed);
      if (n != _noteSeen[t]) { _noteSeen[t] = n; _noteAt[t] = CACurrentMediaTime(); }
   }
   [self followLfos];
   [self followPatterns];
   for (int i = 0; i < _n; ++i) {
      if (![self visible:&_c[i]]) continue;
      const uint64_t s = [self signature:&_c[i]];
      if (s != _sig[i]) { _sig[i] = s; [self setNeedsDisplayInRect:NSInsetRect(_c[i].r, -3, -3)]; }
   }
}
- (void)startRefresh {
   if (_refresh || !self.window) return;
   for (int t = 0; t < UI_STEPS; ++t) _noteSeen[t] = atomic_load_explicit(&_ui->notes[t], memory_order_relaxed);   /* notes played while closed are old news */
   __weak MTEditorView *weak = self;
   _escape = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *e) {
      MTEditorView *view = weak;   /* strong until this returns: the host may destroy the editor inside its answer */
      return view ? [view escape:e] : e;
   }];
   if (@available(macOS 14.0, *)) {
      CADisplayLink *link = [self displayLinkWithTarget:self selector:@selector(tick:)];
      link.preferredFrameRateRange = CAFrameRateRangeMake(30, 120, 120);
      [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
      _refresh = link;
   } else {
      NSTimer *t = [NSTimer timerWithTimeInterval:1.0 / 60.0 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
      [NSRunLoop.mainRunLoop addTimer:t forMode:NSRunLoopCommonModes];
      _refresh = t;
   }
}
- (void)stopRefresh {
   [_refresh invalidate];   /* both retain their target and would keep ticking */
   _refresh = nil;
   if (_escape) [NSEvent removeMonitor:_escape];
   _escape = nil;
}
/* Up, Down and Return move in a list and pick from it. Esc closes a list, else puts back a pin being dragged, else closes a setup window, else lets go of latched trigs, else of a selected page, else closes the editor. A monitor sees it whatever has the window's keys,
 * so it works with KEYBOARD CAPTURE off; every other key, and Esc in a text field, passes by. */
- (NSEvent *)escape:(NSEvent *)e {
   const NSEventModifierFlags mods = NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption | NSEventModifierFlagShift;
   if (_list >= 0 && !(e.modifierFlags & mods) && self.window && e.window == self.window) {   /* a list's keys: Up, Down, Return or Enter */
      const int by = e.keyCode == 126 ? -1 : e.keyCode == 125 ? 1 : 0;
      if (by) { [self listBy:by]; return nil; }
      if (e.keyCode == 36 || e.keyCode == 76) {
         if (e.isARepeat) return nil;
         if (_listRow >= 0) [self pick:_listRow]; else [self closeList];
         return nil;
      }
   }
   if (_setup < 0 && _list < 0 && !_field && [self held] && !(e.modifierFlags & mods) && self.window && e.window == self.window) {   /* held steps' notes */
      const int by = e.keyCode == 126 ? 1 : e.keyCode == 125 ? -1 : e.keyCode == 124 ? 12 : e.keyCode == 123 ? -12 : 0;
      if (by) { [self moveNotes:by]; return nil; }
   }
   if (_setup == 2 && _list < 0 && !_field && !(e.modifierFlags & mods) && self.window && e.window == self.window) {   /* the grid's: the arrows and Return */
      const int dx = e.keyCode == 123 ? -1 : e.keyCode == 124 ? 1 : 0, dy = e.keyCode == 126 ? -1 : e.keyCode == 125 ? 1 : 0;
      if (dx || dy) {
         const int col = _cursor % 16 + dx, row = _cursor / 16 + dy;   /* it stops at the edges */
         [self moveCursor:16 * (row < 0 ? 0 : row > 7 ? 7 : row) + (col < 0 ? 0 : col > 15 ? 15 : col)];
         return nil;
      }
      if (e.keyCode == 36 || e.keyCode == 76) {
         if (!e.isARepeat) [self pickPattern:_cursor];
         return nil;
      }
   }
   if (e.keyCode != 53 || e.modifierFlags & mods || !self.window || e.window != self.window) return e;
   if (_field || [self.window.firstResponder isKindOfClass:NSText.class]) return e;
   if (e.isARepeat) return nil;   /* one press does one thing */
   if (_list >= 0) { [self closeList]; return nil; }
   if (_pin >= 0) { [self endPin:NO]; return nil; }
   if (_setup >= 0) { [self showSetup:-1]; return nil; }
   if (_heldLatch) { _heldLatch = 0; return nil; }
   if (_pageSel) { _pageSel = NO; return nil; }
   NSWindow *w = self.window;   /* touch nothing of self after closing: the host may destroy the editor inside it */
   if (mt_ui_close_by_window(_p) && w.styleMask & NSWindowStyleMaskClosable) { [w performClose:nil]; return nil; }
   return mt_ui_close(_p) ? nil : e;
}
- (void)viewWillMoveToWindow:(NSWindow *)w {
   NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
   if (self.window) {
      [nc removeObserver:self name:NSWindowDidResignKeyNotification object:self.window];
      [nc removeObserver:self name:NSWindowDidBecomeKeyNotification object:self.window];
      [nc removeObserver:self name:NSWindowWillCloseNotification object:self.window];
   }
   if (!w) { [self closeEditing]; [self stopRefresh]; }
}
- (void)viewDidMoveToWindow {
   if (!self.window) return;
   NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
   [nc addObserver:self selector:@selector(windowResigned:) name:NSWindowDidResignKeyNotification object:self.window];
   [nc addObserver:self selector:@selector(windowBecameKey:) name:NSWindowDidBecomeKeyNotification object:self.window];
   [nc addObserver:self selector:@selector(windowClosing:) name:NSWindowWillCloseNotification object:self.window];
   [self startRefresh];
   [self takeKeys];   /* the window may be key already */
}
/* Does not make the window key: the editor takes keys only once its window has the focus. */
- (void)takeKeys { if (_keys && !_field) [self.window makeFirstResponder:self]; }
/* A key released while another window has focus never arrives. */
- (void)windowResigned:(NSNotification *)n { (void)n; [self letKeysGo]; [self closeField:2]; }
- (void)windowBecameKey:(NSNotification *)n { (void)n; [self takeKeys]; }
- (void)windowClosing:(NSNotification *)n { (void)n; [self closeEditing]; }

/* The window is going away: no trig stays held and no gesture stays open. */
- (void)closeEditing {
   [self closeList];
   [_menu cancelTrackingWithoutAnimation];
   [self closeField:2];
   [self endPin:NO];
   _heldMouse = _heldKey = _heldLatch = 0;
   _pageSel = NO;
   if (_dragId >= 0) [self endDrag];
   _dragCtl = -1;
   [self endScroll];
   mt_ui_rec(_p, NO);
   _erasing = 0;
   [self sizeSettled];
   self.needsDisplay = YES;
}
/* Bitwig (6.1.10) resizes its window as it is dragged, then asks adjust_size and gives the window the answer, its top left
 * corner staying. Dragged by the left or the top, the window would wander: what is not dragged is put back. */
- (void)viewWillStartLiveResize {
   [super viewWillStartLiveResize];
   const NSRect f = _liveFrame = _liveLast = self.window.frame;
   const NSPoint m = NSEvent.mouseLocation;
   const BOOL left = fabs(m.x - NSMinX(f)) <= kGrab, top = fabs(m.y - NSMaxY(f)) <= kGrab;
   _liveSides = (left || fabs(m.x - NSMaxX(f)) <= kGrab) | (top || fabs(m.y - NSMinY(f)) <= kGrab) << 1;
   _liveEdges = left | top << 1;
   _liveSeen = _liveSides != 0;   /* else what moves tells what is dragged */
   _liveShift = NO;
}
- (BOOL)windowDragged { return self.inLiveResize && NSEvent.pressedMouseButtons & 1; }   /* a zoom has no button down */
- (int)draggedWidth:(BOOL)w height:(BOOL)h {
   if (![self windowDragged]) return 0;
   if (_liveSeen) return _liveSides;
   const NSRect f = self.window.frame;
   if (!(NSEvent.modifierFlags & (NSEventModifierFlagOption | NSEventModifierFlagShift)))   /* they move edges that are not dragged */
      _liveEdges |= (NSMinX(f) != NSMinX(_liveLast)) | (NSMaxY(f) != NSMaxY(_liveLast)) << 1;
   return _liveSides |= w | h << 1;
}
/* With Option AppKit turns the window around the centre it has when Option goes down, so both its axes keep that. With Shift
 * it also moves the two edges beside a dragged one, which are put back: the window has its shape anyway. */
- (void)holdEdges {
   if (![self windowDragged]) return;
   const NSEventModifierFlags mods = NSEvent.modifierFlags;
   const BOOL mid = (mods & NSEventModifierFlagOption) != 0, shift = _liveShift |= (mods & NSEventModifierFlagShift) != 0;   /* let go, AppKit starts from its own edges */
   if (mid != _liveMid) { _liveMid = mid; _liveFrame = _liveLast; }
   const NSRect s = _liveFrame, f = self.window.frame;
   NSPoint o = f.origin;
   if (mid) o = NSMakePoint(round(NSMidX(s) - f.size.width / 2), round(NSMidY(s) - f.size.height / 2));
   else if (_liveSeen || !shift) {
      if (_liveEdges & 1) o.x = NSMaxX(s) - f.size.width;
      else if (shift) o.x = NSMinX(s);
      if (_liveEdges & 2) o.y = NSMinY(s);
      else if (shift) o.y = NSMaxY(s) - f.size.height;
   }
   if (!NSEqualPoints(o, f.origin)) [self.window setFrameOrigin:o];
   _liveLast = self.window.frame;
}
/* A resize is many sizes: the host is told once it has paused, or when the editor closes. */
- (void)resized { _resizedAt = CACurrentMediaTime(); }
- (void)sizeSettled {
   if (_resizedAt) mt_ui_resized(_p);
   _resizedAt = 0;
}
- (void)endDrag {
   if (_dragGesture) mt_ui_end(_p, _dragId);
   if (_dragRec) mt_ui_rec_hold(_p, -1, 0);
   _dragGesture = _dragRec = NO;
   _dragCtl = _dragId = -1;
   mt_ui_change_end(_p);
}
- (void)endScroll {
   if (_scrollId >= 0 && !_scrollIsLock && !_scrollRec) mt_ui_end(_p, _scrollId);
   if (_scrollId >= 0 && _scrollIsLock) mt_ui_change_end(_p);
   if (_scrollId >= 0 && _scrollRec) mt_ui_rec_hold(_p, -1, 0);
   _scrollId = -1;
}
/* A twist belongs to the trigs held when it began, and to the recording. When they change, the rest of it
 * does nothing, so a trackpad's momentum cannot spill from a lock into the kit value,
 * or from the kit value into a lock. One begun before the recording stays the kit's. */
- (void)checkHolds {
   const unsigned h = [self held];
   if (_dragId >= 0 && (h != _dragHeld || (_dragRec && ![self recording]))) [self endDrag];
   if (_scrollId >= 0 && _scrollRec && ![self recording]) { [self endScroll]; _scrollDead = YES; }
   if (_pin >= 0 && h != _dragHeld) [self endPin:YES];
   if (h != _scrollHeld) { [self endScroll]; _scrollDead = YES; }
   if (_list >= 0 && _listSteps && !h) [self closeList];   /* a list opened for held trigs goes with the last of them */
}

/* ---- the pin: an LFO's PAGE and DEST, dragged from its tab onto a knob ------------------ */

- (void)resetCursorRects {
   if (_setup >= 0) return;   /* a setup window covers the tabs */
   if (_pin >= 0) [self addCursorRect:self.bounds cursor:NSCursor.closedHandCursor];
   else for (int l = 0; l < 3; ++l) [self addCursorRect:pinRect(l) cursor:NSCursor.openHandCursor];
}
/* What those rects say where the pin is, at once: AppKit leaves the pointer alone while a button is down. */
- (void)pinCursor {
   NSCursor *cursor = _pin >= 0 ? NSCursor.closedHandCursor : NSCursor.arrowCursor;
   for (int l = 0; l < 3; ++l)
      if (_pin < 0 && NSPointInRect(_pinAt, pinRect(l))) cursor = NSCursor.openHandCursor;
   [cursor set];
}
- (void)startPin:(int)l at:(NSPoint)pt loose:(BOOL)loose {
   [self endScroll];
   [self setHover:-1];
   _pin = _ui->pin = l;
   _pinLoose = loose;
   _pinPage = -1;
   _pinAt = pt;
   _dragHeld = [self held];
   _edited |= _dragHeld;   /* a key let go now is no tap */
   _ui->pin_steps = 0;
   _ui->pin_pat = atomic_load_explicit(&_ui->cur, memory_order_relaxed);
   for (int s = 0; s < UI_PAGE; ++s)
      if (_dragHeld >> s & 1) _ui->pin_steps |= 1ull << [self stepOf:s];
   for (int k = 0; k < 2; ++k) {
      _ui->pin_kit[k] = (int)lrint([self shown:P_LFO + 8 * l + k]);
      for (int t = 0; t < UI_STEPS; ++t) _ui->pin_lock[t][k] = atomic_load_explicit(&_ui->pat[_ui->pin_pat].lock[t][P_LFO + 8 * l + k], memory_order_relaxed);
   }
   if (!loose) mt_ui_change_begin(_p);   /* ended by letGoPin; a loose one may hang for long, and the host's undo must not */
   [self.window invalidateCursorRectsForView:self];
   [self pinCursor];
   self.needsDisplay = YES;
}
/* Points it at a destination, heard at once: page -1 is none, so as it was. */
- (void)pinTo:(int)page dest:(int)dest {
   if (page == _pinPage && (page < 0 || dest == _pinDest)) return;
   _pinPage = page;
   _pinDest = dest;
   for (int k = 0; k < 2; ++k) {
      const int ident = P_LFO + 8 * _pin + k, v = k ? dest : page;
      if (!_ui->pin_steps) mt_ui_try(_p, ident, page < 0 ? _ui->pin_kit[k] : v);
      for (int t = 0; t < UI_STEPS; ++t)
         if (_ui->pin_steps >> t & 1) atomic_store_explicit(&_ui->pat[_ui->pin_pat].lock[t][ident], (int8_t)(page < 0 ? _ui->pin_lock[t][k] : v), memory_order_relaxed);
   }
}
- (void)movePin:(NSPoint)pt {
   const int i = [self hit:pt];
   const Ctl *c = i >= 0 ? &_c[i] : NULL;
   const int ident = c && c->kind == C_KNOB ? [self paramOf:c] : -1;
   _pinAt = pt;
   _pinOver = i;
   if (c && c->kind == C_TAB) _tab = c->id;   /* so it can be dropped on another LFO's knobs */
   if (ident >= 0 && !mt_ui_unused(_p, ident)) [self pinTo:ident / 8 + 1 dest:ident % 8];   /* PAGE's list is in the knobs' order */
   else if (NSPointInRect(pt, pitchRect())) [self pinTo:0 dest:_ui->pin_kit[0] ? (int)_info[P_LFO + 1].default_value : _ui->pin_kit[1]];   /* DEST is the range */
   else [self pinTo:-1 dest:0];
   [self pinCursor];
   self.needsDisplay = YES;
   [self tick:nil];
}
/* keep: it was dropped, so what it points at stays, as one undo step. */
- (void)endPin:(BOOL)keep {
   if (_pin < 0) return;
   if (!keep) [self pinTo:-1 dest:0];
   _ui->pin = -1;   /* the host saves the state in its undo step */
   BOOL moved = !_ui->pin_steps && (_pinPage != _ui->pin_kit[0] || _pinDest != _ui->pin_kit[1]);
   for (int t = 0; t < UI_STEPS; ++t)
      if (_ui->pin_steps >> t & 1) moved |= _pinPage != _ui->pin_lock[t][0] || _pinDest != _ui->pin_lock[t][1];
   if (_pinPage >= 0 && moved) {
      char name[64];
      snprintf(name, sizeof name, "%sLFO%d to %s", _ui->pin_steps ? "Lock " : "", _pin + 1, _pinPage ? _info[8 * (_pinPage - 1) + _pinDest].name : "PTCH");
      if (!_ui->pin_steps) mt_ui_tried(_p);
      mt_ui_pattern_changed(_p, name);
   }
   [self letGoPin];
}
- (void)letGoPin {
   mt_ui_change_end(_p);
   _tab = _pin;   /* whose DPTH is what to turn next */
   _pin = _ui->pin = _dragCtl = -1;
   _pinLoose = NO;
   [self.window invalidateCursorRectsForView:self];
   [self pinCursor];
   self.needsDisplay = YES;
}
/* A state loaded meanwhile stays as it is: what a pin would put back is the old one's. */
- (void)loaded {
   [self closeList];
   if (_pin >= 0) [self letGoPin];
}
/* A right-click on a pin takes it without a button held. The next one puts it back, anywhere, or takes another pin instead. */
- (void)rightPin:(NSPoint)pt {
   const int was = _pin, i = [self hit:pt];
   _pinAt = pt;   /* for the pointer */
   [self endPin:NO];
   if (i >= 0 && _c[i].kind == C_TAB && _c[i].id != was && NSPointInRect(pt, pinRect(_c[i].id))) {
      [self closeField:2];
      _tab = _c[i].id;
      [self startPin:_tab at:pt loose:YES];
   }
   [self tick:nil];
}
/* A press while it is loose: on a knob it drops it there, elsewhere it does nothing. */
- (void)pressPin:(NSEvent *)e at:(NSPoint)pt {
   if (e.modifierFlags & NSEventModifierFlagControl) { [self rightPin:pt]; return; }
   [self movePin:pt];
   if (_pin < 0 || _pinPage < 0) return;
   [self endPin:YES];
   _pinPressed = YES;
   [self hoverAt:e];
   [self tick:nil];
}
/* What a pin cannot go to is gray; a cable goes from its tab to the mouse. */
- (void)drawPin:(CGContextRef)g {
   [C(BG, 0.7) setFill];
   NSRectFillUsingOperation(NSMakeRect(1216, 0, MT_GUI_W - 1216, MT_GUI_H), NSCompositingOperationSourceOver);
   NSRectFillUsingOperation(NSMakeRect(0, 268, 1216, MT_GUI_H - 268), NSCompositingOperationSourceOver);
   if (_pinPage > 0) strokeRound(NSInsetRect(_c[_pinOver].r, 2, 1), 6, 1.5, C(PLUME, 1));
   const NSRect from = pinRect(_pin);
   CGContextSetStrokeColorWithColor(g, C(PLUME, 0.7).CGColor);
   CGContextSetLineWidth(g, 1.5);
   CGContextBeginPath(g);
   CGContextMoveToPoint(g, from.origin.x + 5, from.origin.y + 5);
   CGContextAddLineToPoint(g, _pinAt.x, _pinAt.y);
   CGContextStrokePath(g);
   const NSRect ptch = pitchRect();   /* over the cable */
   fillRound(ptch, 5, C(_pinPage == 0 ? PLUME : PANEL, 1));
   strokeRound(ptch, 5, 1, C(PLUME, 1));
   drawText("PTCH", NSMakeRect(ptch.origin.x, ptch.origin.y + 3, ptch.size.width, 15), 11, NSFontWeightSemibold, C(_pinPage == 0 ? DARK : TEXT, 1), NSTextAlignmentCenter);
   if (_pinPage) fillRound(NSMakeRect(_pinAt.x - 4, _pinAt.y - 4, 8, 8), 4, C(PLUME, 1));   /* not over a lit PTCH */
}

/* ---- editing --------------------------------------------------------------------- */

- (BOOL)reaches:(const Ctl *)c {
   if (c->kind == C_TITLE || ![self visible:c]) return NO;
   if (_setup >= 0 && c->section < S_VEL && c->kind != C_SETUP && c->kind != C_PATTERN) return NO;   /* an open window takes the mouse */
   return !((c->kind >= C_COPY && c->kind <= C_PASTE) || (c->kind >= C_PCOPY && c->kind <= C_PLOCKS)) || [self copyButtonShown:c];
}
- (int)hit:(NSPoint)pt {
   for (int i = 0; i < _n; ++i) {
      if (![self reaches:&_c[i]]) continue;
      if (_c[i].kind == C_PAD) {
         const NSPoint o = NSMakePoint(NSMidX(_c[i].r), _c[i].r.origin.y + 49);
         if (pt.x >= _c[i].r.origin.x && pt.x < NSMaxX(_c[i].r) && pt.y >= _c[i].r.origin.y && hypot(pt.x - o.x, fmax(0, pt.y - o.y)) <= 24) return i;
      } else if (NSPointInRect(pt, [self boxOf:&_c[i]])) return i;
   }
   return -1;
}
/* An edit of the pattern, named for the host's undo list: "Lock FILT BASE". */
- (void)changed:(const char *)what param:(int)ident {
   char t[64];
   snprintf(t, sizeof t, "%s %s", what, _info[ident].name);
   mt_ui_pattern_changed(_p, t);
}
/* The held trigs as steps of the pattern. */
- (uint64_t)heldSteps {
   uint64_t m = 0;
   for (int t = 0; t < UI_PAGE; ++t)
      if ([self held] >> t & 1) m |= 1ull << [self stepOf:t];
   return m;
}
/* x: the lock, or -1 to unlock. */
- (void)lock:(int)ident steps:(uint64_t)steps value:(int)x {
   MtPattern *q = [self pat];
   for (int t = 0; t < UI_STEPS; ++t)
      if (steps >> t & 1) atomic_store_explicit(&q->lock[t][ident], (int8_t)x, memory_order_relaxed);
   [self changed:x < 0 ? "Unlock" : "Lock" param:ident];
}
- (void)writeLock:(int)ident value:(double)v {
   _edited |= [self held];
   [self lock:ident steps:[self heldSteps] value:(int)lrint([self clampTo:ident value:v])];
}
- (void)clearLock:(int)ident {
   _edited |= [self held];
   [self lock:ident steps:[self heldSteps] value:-1];
}
/* Whether a knob moved now records: the kit's lockable ones do. */
- (BOOL)turns:(int)ident { return ident < UI_LOCKS && ![self held] && [self recording]; }
/* Taken by a press or a scroll, it locks the steps to come, turned or not, until let go. */
- (double)take:(int)ident {
   const double v = [self sounding:ident];
   _recValue = (int)lrint(v);
   mt_ui_rec_hold(_p, ident, v);
   return v;
}
- (void)turn:(int)ident value:(double)v {
   const int x = (int)lrint([self clampTo:ident value:v]);
   if (x == _recValue) return;
   _recValue = x;
   mt_ui_rec_hold(_p, ident, x);
   mt_ui_rec_turn(_p, ident, x);
}
/* A tap places a trig on ALL, the unit's TRIG SELECT default: the three trigs with the last note played (0x47), or takes a
 * step's trigs away (0x4f). With Shift it is a NOTE OFF, the unit's FUNCTION + TRIG. */
- (void)toggleTrig:(int)pad {
   const int t = [self stepOf:pad];
   const unsigned b = [self bits:t];
   const BOOL shift = (_downShift >> pad & 1) != 0, all = !shift && (b & 7) != 7, off = shift && !(b & 8);
   [self setBits:all ? 0x47 : off ? 8 : 0 step:t];
   if (all) atomic_store_explicit(&[self pat]->pitch[t], (uint8_t)[self lastKey], memory_order_relaxed);
   mt_ui_pattern_changed(_p, off ? "Note Off" : all ? "Trig" : "Clear Trig");
}
- (void)padDown:(int)step shift:(BOOL)shift {
   _downAt[step] = CACurrentMediaTime();
   _edited &= ~(1u << step);
   _downShift = shift ? _downShift | 1u << step : _downShift & ~(1u << step);
}
/* A tap toggles the trig; a longer press, or one that edited a lock, leaves it alone. */
- (void)padUp:(int)step {
   if (!(_edited >> step & 1) && CACurrentMediaTime() - _downAt[step] < kTapSeconds) [self toggleTrig:step];
}
/* A host's note while steps are held: theirs, with the three trigs, as a key played while holding a [TRIG] on the unit. Played
 * while another key is down, it is a chord's next note instead, on a step with a pitch: up to five, each once. */
- (void)noteSteps:(uint64_t)steps key:(int)key chord:(BOOL)chord {
   MtPattern *q = [self pat];
   BOOL added = NO;
   for (int t = 0; t < UI_STEPS; ++t) {
      if (!(steps >> t & 1)) continue;
      const int base = atomic_load_explicit(&q->pitch[t], memory_order_relaxed);
      if (chord && base != UI_NO_PITCH) {
         if (base == key) continue;
         for (int c = 0; c < UI_CHORD; ++c) {
            const int x = atomic_load_explicit(&q->chord[t][c], memory_order_relaxed);
            if (x == key) break;
            if (x == UI_NO_PITCH) { atomic_store_explicit(&q->chord[t][c], (uint8_t)key, memory_order_relaxed); added = YES; break; }
         }
         continue;
      }
      [self setBits:0x47 step:t];
      atomic_store_explicit(&q->pitch[t], (uint8_t)key, memory_order_relaxed);
      for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&q->chord[t][c], UI_NO_PITCH, memory_order_relaxed);
      added = YES;
   }
   _edited |= [self held];   /* letting go is no tap */
   if (added) mt_ui_pattern_changed(_p, chord ? "Chord Note" : "Note");
}
/* The arrows while steps are held move their notes, as the unit's while a [TRIG] is held: Up and Down a semitone, Left and Right
 * an octave. A step with no pitch takes the last note played first. */
- (BOOL)moveNotes:(int)by {
   const uint64_t steps = [self heldSteps];
   MtPattern *q = [self pat];
   BOOL moved = NO;
   for (int t = 0; t < UI_STEPS; ++t) {
      if (!(steps >> t & 1)) continue;
      int p = atomic_load_explicit(&q->pitch[t], memory_order_relaxed);
      if (p == UI_NO_PITCH) p = [self lastKey];
      p = p + by < 0 ? 0 : p + by > 127 ? 127 : p + by;
      atomic_store_explicit(&q->pitch[t], (uint8_t)p, memory_order_relaxed);
      moved = YES;
   }
   _edited |= [self held];
   if (moved) mt_ui_pattern_changed(_p, "Note");
   return moved;
}
/* ERASE, until its button and its key are both up, or REC is off (see tick:). */
- (void)erase:(BOOL)on by:(int)who {
   _erasing = on ? _erasing | who : _erasing & ~who;
   atomic_store_explicit(&_ui->erase, _erasing && [self armed], memory_order_relaxed);
}
/* A press on REC or its key turns it on or off. Held down longer than a tap, it is on until it is let go. */
- (void)rec:(BOOL)down by:(int)who {
   if (down) {
      mt_ui_rec(_p, ![self armed]);
      _recBy = who;
      _recAt = CACurrentMediaTime();
   } else if (_recBy == who) {
      _recBy = 0;
      if (CACurrentMediaTime() - _recAt >= kTapSeconds) mt_ui_rec(_p, NO);
   }
}
- (void)letKeysGo {
   _heldKey = 0;
   [self erase:NO by:2];
   [self rec:NO by:2];
}
/* Nothing to clear is no edit, but the held trigs' keys were no taps. */
- (void)clearLocks {
   const unsigned h = [self held];
   _edited |= h;
   if (![self canClear]) return;
   MtPattern *q = [self pat];
   for (int t = 0; t < UI_PAGE; ++t)
      if (h >> t & 1)
         for (int id = 0; id < UI_LOCKS; ++id) atomic_store_explicit(&q->lock[[self stepOf:t]][id], -1, memory_order_relaxed);
   mt_ui_pattern_changed(_p, "Clear Locks");
}
- (void)setKeys:(BOOL)on {
   _keys = on;
   if (on) { [self.window makeKeyWindow]; [self.window makeFirstResponder:self]; }
   else {
      [self letKeysGo];
      if (self.window.firstResponder == self) [self.window makeFirstResponder:nil];
   }
}

/* macOS selects the window under a left click, ctrl-click included, and makes its app the active one; under a right
 * click it does neither, and the keys (Esc, KEYBOARD CAPTURE) stay with Bitwig, whose plug-in windows are another app's. */
- (void)selectWindow {
   if (!NSApp.isActive) {
      if (@available(macOS 14.0, *)) [NSApp activate];
      else [NSApp activateIgnoringOtherApps:YES];
   }
   if (!self.window.isKeyWindow) [self.window makeKeyAndOrderFront:nil];
}
- (void)rightMouseDown:(NSEvent *)e {
   [self selectWindow];
   if (_list >= 0) { [self closeList]; return; }
   const NSPoint pt = [self convertPoint:e.locationInWindow fromView:nil];
   const int i = [self hit:pt];
   if (_pinLoose || (i >= 0 && _c[i].kind == C_TAB && _dragCtl < 0)) [self rightPin:pt];
   else if (i >= 0 && _c[i].kind == C_PAD) _heldLatch ^= 1u << _c[i].id;
   else if (i >= 0 && _c[i].kind == C_PAGE && _dragCtl < 0) [self selectPage:_c[i].id];
   else if (i >= 0 && _c[i].kind == C_GRID) [self moveCursor:[self cellAt:pt]];
   else if (i >= 0 && _c[i].kind == C_SIZE && _dragCtl < 0) [self openSizes:&_c[i]];
}
- (void)rightMouseDragged:(NSEvent *)e {   /* not a mouseMoved: the button may still be down */
   if (_pinLoose) [self movePin:[self convertPoint:e.locationInWindow fromView:nil]];
}
- (void)mouseDown:(NSEvent *)e {
   const NSPoint pt = [self convertPoint:e.locationInWindow fromView:nil];
   if (_list >= 0) {   /* a click on a line picks it, anywhere else closes the list */
      const int k = [self listRowAt:pt];
      if (k >= 0) [self pick:k]; else [self closeList];
      return;
   }
   if (e.clickCount > 1 && _pinPressed) return;
   _pinPressed = NO;
   if (_pinLoose) { [self pressPin:e at:pt]; return; }
   [self closeField:2];   /* a click elsewhere takes what was typed */
   int i = [self hit:pt];
   if (i < 0) i = [self valueHit:pt];   /* a knob's value line: a double-click types it, nothing turns it */
   if (_setup >= 0 && i < 0 && !NSPointInRect(pt, [self setupRect:_setup])) { [self showSetup:-1]; return; }   /* a click outside closes it */
   if (i < 0) return;
   const Ctl *c = &_c[i];
   switch (c->kind) {
   case C_PAD:
      if (e.modifierFlags & NSEventModifierFlagControl) { _heldLatch ^= 1u << c->id; return; }   /* ctrl-click is right-click */
      _heldMouse |= 1u << c->id;
      [self padDown:c->id shift:(e.modifierFlags & NSEventModifierFlagShift) != 0];
      _dragCtl = i;
      break;
   case C_TAB:
      if (e.modifierFlags & NSEventModifierFlagControl && NSPointInRect(pt, pinRect(c->id))) { [self rightPin:pt]; return; }
      _tab = c->id;
      _dragCtl = i;
      if (NSPointInRect(pt, pinRect(c->id))) [self startPin:c->id at:pt loose:NO];
      break;
   case C_PAGE:
      if (e.modifierFlags & NSEventModifierFlagControl) { [self selectPage:c->id]; return; }
      /* past the end, or a double-click: the pattern ends with this page, as the unit's SCALE sets whole pages */
      if (c->id > [self lastPage] || e.clickCount == 2) mt_ui_set_length(_p, UI_PAGE * (c->id + 1));
      [self showPage:c->id];
      _dragCtl = i;
      break;
   case C_SETUP: [self showSetup:_setup == c->id ? -1 : c->id]; break;
   case C_LANES: _laneSet ^= 1; break;
   case C_TRACK: if (c->id != _track) mt_ui_show_track(_p, c->id); break;   /* the host brings that track's editor in place of this one */
   case C_MACHINE: [self openMachines:i]; break;
   case C_PATTERN: [self showSetup:_setup == 2 ? -1 : 2]; break;
   case C_CLOSE: [self showSetup:-1]; break;
   case C_PCHANGE: mt_ui_set(_p, P_PAT_NOW, c->id); break;
   case C_LANE: {   /* the one trig, as the unit's TRIG SELECT on AMP, FILTER or LFO: no pitch comes with it; a NOTE OFF goes */
      const int pad = [self laneAt:pt];
      if (pad < 0) break;
      const int t = [self stepOf:pad];
      if (_laneSet) {   /* the step in the track's slide or swing track */
         if (c->id < 2) mt_ui_track_toggle(_p, c->id, t);
         break;
      }
      MtPattern *q = [self pat];
      atomic_fetch_and_explicit(&q->mask[UI_OFF], ~(1ull << t), memory_order_relaxed);
      atomic_fetch_xor_explicit(&q->mask[c->id], 1ull << t, memory_order_relaxed);
      static const char *const names[3] = {"AMP Trig", "FILT Trig", "LFO Trig"};
      mt_ui_pattern_changed(_p, names[c->id]);
      break;
   }
   case C_GRID: {   /* a click picks one; ctrl-click, as right-click, only puts CPY and PST there */
      const int k = [self cellAt:pt];
      if (k < 0) break;
      if (e.modifierFlags & NSEventModifierFlagControl) [self moveCursor:k];
      else [self pickPattern:k];
      break;
   }
   case C_GCOPY: case C_GPASTE:
      if ([self copyButtonEnabled:c]) {
         if (c->kind == C_GCOPY) mt_ui_copy_pattern(_p, _cursor); else mt_ui_paste_pattern(_p, _cursor);
         _hasAt = 0;
         _flashCtl = i;
         _flashAt = CACurrentMediaTime();
      }
      break;
   case C_SPEED: {
      MtPattern *q = [self pat];
      atomic_store_explicit(&q->speed, (int8_t)((atomic_load_explicit(&q->speed, memory_order_relaxed) + 1) & 3), memory_order_relaxed);
      mt_ui_pattern_changed(_p, "Speed");
      break;
   }
   case C_LEN:
      if (e.clickCount == 2) { mt_ui_set_length(_p, 16); break; }
      _lenValue = [self length];
      _dragCtl = i;
      _dragLast = pt;
      mt_ui_change_begin(_p);
      break;
   case C_KEYS: [self setKeys:!_keys]; break;
   case C_KEEP: if ([self keepable]) mt_ui_keep_keys(_p, _keys); break;
   case C_REC: [self rec:YES by:1]; break;
   case C_ERASE: [self erase:YES by:1]; break;   /* until mouseUp */
   case C_SIZE: [self openSizes:c]; return;   /* the editor may be gone */
   case C_SWITCH: mt_ui_set(_p, c->id, [self base:c->id] >= 0.5 ? 0 : 1); break;
   case C_COPY: case C_PASTE:
      _edited |= 1u << c->id;        /* so releasing the key does not count as a tap */
      if ([self copyButtonEnabled:c]) {
         if (c->kind == C_COPY) [self copyStep:[self stepOf:c->id]]; else [self pasteStep:[self stepOf:c->id]];
         _flashCtl = i;
         _flashAt = CACurrentMediaTime();
      }
      break;
   case C_PCOPY: case C_PPASTE: case C_PLOCKS:
      _edited |= [self held];
      if ([self copyButtonEnabled:c]) {
         if (c->kind == C_PCOPY) mt_ui_copy_page(_p, _page); else mt_ui_paste_page(_p, _page, c->kind == C_PLOCKS);
         _flashCtl = i;
         _flashAt = CACurrentMediaTime();
      }
      break;
   case C_CLEAR: [self clearLocks]; break;
   case C_KNOB: case C_SLIDER: {
      const int ident = [self paramOf:c];
      if (mt_ui_unused(_p, ident)) return;
      [self endScroll];
      const BOOL lockEdit = [self held] && ident < UI_LOCKS, rec = [self turns:ident];
      if (e.clickCount == 2 && NSPointInRect(pt, [self valueArea:c])) { if ([self listed:ident]) [self openList:i]; else [self openField:i]; return; }   /* the editor may be gone */
      if (!NSPointInRect(pt, [self boxOf:c])) return;
      if (e.clickCount == 2 && !lockEdit) {
         if (rec) mt_ui_rec_turn(_p, ident, _info[ident].default_value);
         else mt_ui_set(_p, ident, _info[ident].default_value);
         return;
      }
      _dragValue = rec ? [self take:ident] : [self shown:ident];
      _dragCtl = i;
      _dragId = ident;
      _dragHeld = [self held];
      _dragLast = pt;
      _dragMoved = NO;
      _dragGesture = !lockEdit && !rec;
      _dragRec = rec;
      if (lockEdit) mt_ui_change_begin(_p);   /* ended by mouseUp or endDrag */
      else if (!rec) mt_ui_begin(_p, ident);
      break;
   }
   }
   [self hoverAt:e];   /* a tab or a window may have put another control here */
   [self tick:nil];
}
- (void)mouseDragged:(NSEvent *)e {
   [self checkHolds];
   const NSPoint pt = [self convertPoint:e.locationInWindow fromView:nil];
   if (_pin >= 0) { [self movePin:pt]; return; }
   if (_dragCtl >= 0 && _c[_dragCtl].kind == C_TAB) {   /* a press on a tab selects whichever tab it slides onto */
      const int i = [self hit:pt];
      if (i >= 0 && _c[i].kind == C_TAB && _c[i].id != _tab) { _tab = _c[i].id; [self tick:nil]; }
      return;
   }
   if (_dragCtl >= 0 && _c[_dragCtl].kind == C_PAGE) {   /* the same for pages, but only those the pattern has */
      const int i = [self hit:pt];
      if (i >= 0 && _c[i].kind == C_PAGE && _c[i].id != _page && _c[i].id <= [self lastPage]) { [self showPage:_c[i].id]; [self tick:nil]; }
      return;
   }
   if (_dragCtl >= 0 && _c[_dragCtl].kind == C_LEN) {   /* 62 steps over 200 points, as a knob's range */
      [self moveLength:(_dragLast.y - pt.y) * 62 / 200 * (e.modifierFlags & NSEventModifierFlagShift ? 0.1 : 1)];
      _dragLast = pt;
      return;
   }
   if (_dragId < 0) return;
   const clap_param_info_t *info = &_info[_dragId];
   const double range = info->max_value - info->min_value, fine = e.modifierFlags & NSEventModifierFlagShift ? 0.1 : 1;
   const double delta = _c[_dragCtl].kind == C_SLIDER ? (pt.x - _dragLast.x) * range / _c[_dragCtl].r.size.width
                                                      : (_dragLast.y - pt.y) * range / 200;
   _dragLast = pt;
   if (delta == 0) return;
   _dragMoved = YES;
   _dragValue = fmin(fmax(_dragValue + delta * fine, info->min_value), info->max_value);   /* the float keeps slow drags moving through steps */
   if (_dragGesture) mt_ui_set(_p, _dragId, _dragValue);
   else if (_dragRec) [self turn:_dragId value:_dragValue];
   else [self writeLock:_dragId value:_dragValue];
   [self tick:nil];
}
- (void)mouseUp:(NSEvent *)e {
   [self checkHolds];
   [self erase:NO by:1];
   [self rec:NO by:1];
   if (_pinLoose) return;   /* its press was not on a knob */
   if (_pin >= 0) {
      [self movePin:[self convertPoint:e.locationInWindow fromView:nil]];
      [self endPin:YES];
   }
   if (_dragCtl >= 0 && _c[_dragCtl].kind == C_PAD) {
      const int step = _c[_dragCtl].id;
      _heldMouse &= ~(1u << step);
      [self padUp:step];
   } else if (_dragId >= 0) {
      if (_dragGesture) mt_ui_end(_p, _dragId);
      else if (_dragRec) mt_ui_rec_hold(_p, -1, 0);
      else if (!_dragMoved) {   /* click a knob while holding a trig: the unit's lock / unlock */
         const int x = [self heldLock:_dragId] >= 0 ? -1 : (int)lrint([self clampTo:_dragId value:[self base:_dragId]]);
         _edited |= [self held];
         [self lock:_dragId steps:[self heldSteps] value:x];
      }
   }
   _dragCtl = _dragId = -1;
   _dragGesture = _dragRec = NO;
   mt_ui_change_end(_p);
   [self hoverAt:e];
   [self tick:nil];
}
/* LEN moves by whole steps; the fraction stays for the next move. */
- (void)moveLength:(double)delta {
   if (lround(_lenValue) != [self length]) _lenValue = [self length];   /* changed elsewhere since */
   _lenValue = fmin(fmax(_lenValue + delta, 2), UI_STEPS);
   if (lround(_lenValue) != [self length]) mt_ui_set_length(_p, (int)lround(_lenValue));
   [self tick:nil];
}
/* How far the fingers or the wheel went, up positive: macOS inverts it for natural scrolling, which a knob does not follow.
 * The glide goes on as the fingers went, whatever its own events say. */
- (double)scrolled:(NSEvent *)e {
   const double dy = e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 1 : 8);
   if (dy && e.momentumPhase == NSEventPhaseNone) _scrollFlip = e.directionInvertedFromDevice;
   return _scrollFlip ? -dy : dy;
}
- (void)scrollWheel:(NSEvent *)e {
   if (_list >= 0) return;   /* the knob under it stays */
   const double px = [self scrolled:e];
   _scrollTouch = (e.phase & (NSEventPhaseBegan | NSEventPhaseStationary | NSEventPhaseChanged)) != 0;
   if (_pin >= 0) return;
   const NSTimeInterval now = CACurrentMediaTime();
   const BOOL wheel = e.phase == NSEventPhaseNone && e.momentumPhase == NSEventPhaseNone;
   const BOOL starts = e.phase == NSEventPhaseBegan || e.phase == NSEventPhaseMayBegin || (wheel && now - _scrollLast > kScrollPause);
   _scrollLast = now;
   if (starts) {
      [self endScroll];
      _scrollDead = NO;
      _scrollHeld = [self held];
   }
   if (_scrollRec) {   /* let go, and whether it glides on is known at once */
      if (e.phase & (NSEventPhaseEnded | NSEventPhaseCancelled)) _scrollUntil = now + kScrollLift;
      if (e.momentumPhase & (NSEventPhaseEnded | NSEventPhaseCancelled)) [self endScroll];
   }
   [self checkHolds];
   const int i = [self hit:[self convertPoint:e.locationInWindow fromView:nil]];
   if (i >= 0 && _c[i].kind == C_LEN) {
      [self moveLength:px * 62 / kScrollSpan * (e.modifierFlags & NSEventModifierFlagShift ? 0.1 : 1)];
      return;
   }
   if (_scrollDead || _dragRec) return;   /* one knob is held at a time */
   if (i < 0 || (_c[i].kind != C_KNOB && _c[i].kind != C_SLIDER)) return;
   const int ident = [self paramOf:&_c[i]];
   if (mt_ui_unused(_p, ident)) return;
   const clap_param_info_t *info = &_info[ident];
   const double delta = px * (info->max_value - info->min_value) / kScrollSpan * (e.modifierFlags & NSEventModifierFlagShift ? 0.1 : 1);
   if (delta == 0) return;         /* a gesture's begin and end events carry none */
   const BOOL lockEdit = [self held] && ident < UI_LOCKS;
   if (_scrollId != ident) {       /* one scroll is one gesture, ended in tick: after a pause */
      [self endScroll];
      _scrollId = ident;
      _scrollIsLock = lockEdit;
      _scrollRec = [self turns:ident];
      _scrollValue = _scrollRec ? [self take:ident] : [self shown:ident];
      if (lockEdit) mt_ui_change_begin(_p);   /* ended by endScroll */
      else if (!_scrollRec) mt_ui_begin(_p, ident);
   }
   _scrollUntil = now + kScrollPause;
   _scrollValue = fmin(fmax(_scrollValue + delta, info->min_value), info->max_value);   /* the float keeps small trackpad moves adding up */
   if (lockEdit) [self writeLock:ident value:_scrollValue];
   else if (_scrollRec) [self turn:ident value:_scrollValue];
   else mt_ui_set(_p, ident, _scrollValue);
   [self tick:nil];
}

/* The trig whose key it is, or K_REC, K_ERASE, K_CLEAR; -1: the host's. */
- (int)padForKey:(NSEvent *)e {
   if (!_keys) return -1;
   for (int i = 0; i < K_COUNT; ++i)
      if (kKeyCode[i] == e.keyCode) return i;
   return -1;
}
- (void)keyDown:(NSEvent *)e {
   const int k = e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption) ? -1 : [self padForKey:e];
   if (k < 0) { [super keyDown:e]; return; }   /* every other key stays the host's */
   if (e.isARepeat) return;
   if (k < UI_PAGE) {
      _heldKey |= 1u << k;
      [self padDown:k shift:(e.modifierFlags & NSEventModifierFlagShift) != 0];
   } else if (_pin < 0) {   /* what their buttons do, which a pin on its way leaves alone */
      if (k == K_REC) [self rec:YES by:2];
      else if (k == K_ERASE) [self erase:YES by:2];
      else [self clearLocks];
   }
   [self tick:nil];
}
/* A release is taken with any modifier, or a hold would not end. */
- (void)keyUp:(NSEvent *)e {
   const int k = [self padForKey:e];
   if (k < 0 || (k < UI_PAGE && !(_heldKey >> k & 1))) { [super keyUp:e]; return; }
   if (k < UI_PAGE) {
      _heldKey &= ~(1u << k);
      [self padUp:k];
   } else if (k == K_REC) [self rec:NO by:2];
   else if (k == K_ERASE) [self erase:NO by:2];
   [self tick:nil];
}
/* macOS tells nobody of a key let go while Cmd is down. */
- (void)flagsChanged:(NSEvent *)e {
   if (e.modifierFlags & NSEventModifierFlagCommand) [self letKeysGo];
   [super flagsChanged:e];
}
@end

/* ---- what the plug-in calls -------------------------------------------------------- */

void *mt_gui_create(const clap_plugin_t *p, MtUi *ui) {
   return (__bridge_retained void *)[[MTEditorView alloc] initWithPlugin:p ui:ui];
}
void mt_gui_destroy(void *gui) {
   MTEditorView *v = (__bridge_transfer MTEditorView *)gui;
   [v closeEditing];
   [v stopRefresh];
   [NSNotificationCenter.defaultCenter removeObserver:v];
   [v removeFromSuperview];
}
void mt_gui_set_parent(void *gui, void *ns_view) {
   [(__bridge NSView *)ns_view addSubview:(__bridge MTEditorView *)gui];
}
void mt_gui_set_size(void *gui, uint32_t w, uint32_t h) {
   MTEditorView *v = (__bridge MTEditorView *)gui;
   [v setFrameSize:NSMakeSize(w, h)];
   [v setBoundsSize:NSMakeSize(MT_GUI_W, MT_GUI_H)];   /* everything is laid out in these units */
   v.needsDisplay = YES;
   [v holdEdges];
}
int mt_gui_dragged(void *gui, bool w, bool h) { return [(__bridge MTEditorView *)gui draggedWidth:w height:h]; }
void mt_gui_resized(void *gui) { [(__bridge MTEditorView *)gui resized]; }
void mt_gui_loaded(void *gui) { [(__bridge MTEditorView *)gui loaded]; }
void mt_gui_show(void *gui) {
   MTEditorView *v = (__bridge MTEditorView *)gui;
   v.hidden = NO;
   [v startRefresh];
   [v takeKeys];   /* hiding gave them up */
}
void mt_gui_hide(void *gui) {
   MTEditorView *v = (__bridge MTEditorView *)gui;
   [v closeEditing];
   [v stopRefresh];
   v.hidden = YES;
}
