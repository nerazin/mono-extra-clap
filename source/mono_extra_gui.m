/* mono_extra_gui.m - Mono Extra's editor: the unit's panel, drawn in Mono Track's look and played with the mouse and the
 * computer keyboard. One NSView, laid out in MX_GUI_W x MX_GUI_H and scaled to any size of that shape.
 * What a button or a turn does, and what the LCD and the LEDs show, is the plug-in's (mono_extra_panel.h).
 * SPDX-License-Identifier: GPL-3.0-only */
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "mono_extra_panel.h"
#include "mono_extra_keys.h"

/* Plug-ins share one host process, and Objective-C classes one namespace: the version keeps builds apart. */
#define PanelView MonoExtraPanelView_0_23_0
#ifndef MT_COMMIT
#define MT_COMMIT "unknown"   /* build_macos.sh passes the git commit */
#endif

static const double kClick = 3;          /* points of a drag that make a click of a knob */
static const double kScrollClick = 8;    /* points of scroll that make one */
static const int kPressed = 7;           /* Control held: a click is so many, as on the unit a knob pressed while it turns (its encoder routine 0x22851e) */
static const double kSpan = 280;         /* a knob's whole range takes at least so many points of a drag, */
static const double kMost = 36;          /* but one value no more than so many (0.20.1, the user's: lists and switches turned too fast) */
static const double kFine = 5;           /* Option held: so many times the points of a drag or a scroll a click (the user's, 0.8.0) */
static const double kScrollRest = 0.3;   /* a scroll idle this long has let go of its knob: its turns were one undo step */
static const double kGrab = 16;          /* points from a window's edges: near two of them AppKit drags the corner (macOS 27) */
static const double kResizePause = 0.5;  /* seconds after which a resize has settled */
static const double kRedrawPause = 0.1;  /* seconds until a text left out is tried again */
static const CGFloat kDial = 22;         /* a knob's dial, up and down and sideways from its centre: only it turns the knob */
enum { MAX_LEG = 160 };

static NSColor *C(unsigned rgb, double a) {
   return [NSColor colorWithSRGBRed:(rgb >> 16 & 255) / 255.0 green:(rgb >> 8 & 255) / 255.0 blue:(rgb & 255) / 255.0 alpha:a];
}
enum : unsigned { BG = 0x141518, PANEL = 0x1d1f24, LINE = 0x31343c, TEXT = 0xd5d8df, MUTED = 0x858a96, VALUE = 0xeef1f6, DARK = 0x101114,
                  CAP = 0x2a2d35, CAP_EDGE = 0x4a4f5a, CAP_DOWN = 0x6b7486, ACCENT = 0x8fd3ff, LED_OFF = 0x2a2e36,
                  LED_RED = 0xff453a, LED_GREEN = 0x32d74b, LED_YELLOW = 0xffd60a, LED_PLAY = 0xf4f8ff, LED_FAR = 0x4f8fd8, LCD_BG = 0x0d1a1c, LCD_ON = 0xd2f7ee, KNOB = 0x2f323a };

static FILE *libraryFile(const char *name, const char *mode) {
   const char *home = getenv("HOME");   /* not NSHomeDirectory(), so a test can point it elsewhere */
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

/* The size new instances open at, outside the projects: a line of the settings file, which the track editor's lines
 * share (mono_track_gui.m keeps the lines it does not know, as this does). */
#define SETTINGS "Application Support/Mono Extra.settings"
static const char kWidth[] = "panel_width ";
static const char kHide[] = "hide_precise ";   /* the track editor's line: Mono Track's editor in this bundle reads it too */
static uint32_t defaultWidth = MX_GUI_W;   /* as last read or set in this process, for the editors to show */
uint32_t mx_gui_default_width(void) {
   FILE *f = libraryFile(SETTINGS, "r");
   char line[512];
   unsigned w = 0;
   while (f && fgets(line, sizeof line, f)) if (!strncmp(line, kWidth, sizeof kWidth - 1)) w = (unsigned)strtoul(line + sizeof kWidth - 1, NULL, 10);
   if (f) fclose(f);
   return defaultWidth = w ? w : MX_GUI_W;
}
static BOOL saveSetting(const char *key, unsigned v) {   /* key with its space; the other lines stay */
   char keep[8192], line[512];
   size_t n = 0;
   FILE *f = libraryFile(SETTINGS, "r");
   while (f && fgets(line, sizeof line, f)) {
      const size_t l = strlen(line);
      if (strncmp(line, key, strlen(key)) && n + l + 1 < sizeof keep) { memcpy(keep + n, line, l); n += l; }
   }
   if (f) fclose(f);
   if (n && keep[n - 1] != '\n') keep[n++] = '\n';
   if (!(f = libraryFile(SETTINGS, "w"))) return NO;
   const BOOL wrote = fwrite(keep, 1, n, f) == n && fprintf(f, "%s%u\n", key, v) > 0;
   return !fclose(f) && wrote;
}
static int percent(double width) { return (int)lround(width * 100 / MX_GUI_W); }

/* Each font is asked for once and kept: asked for at every drawing, macOS returned none about once in half a million calls. */
static NSFont *mono(CGFloat size, NSFontWeight w) {
   static NSMutableDictionary<NSNumber *, NSFont *> *kept;
   if (!kept) kept = [NSMutableDictionary new];
   NSNumber *key = @(size * 100 + w);
   NSFont *f = kept[key];
   if (!f && (f = [NSFont monospacedSystemFontOfSize:size weight:w])) kept[key] = f;
   return f;
}
static BOOL textMissed;   /* the drawing in progress left a text out */
static void drawText(const char *s, NSRect r, CGFloat size, NSFontWeight w, NSColor *color, NSTextAlignment align) {
   NSFont *font = mono(size, w);
   NSMutableParagraphStyle *p = [NSMutableParagraphStyle new];
   if (!font || !color || !p) {   /* a nil in the literal below throws, and AppKit then kills the host */
      textMissed = YES;
      static time_t said;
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
   CGContextSetStrokeColorWithColor(g, c.CGColor);
   CGContextSetLineWidth(g, width);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextBeginPath(g);
   CGContextAddArc(g, o.x, o.y, r, knobAngle(f0), knobAngle(f1), 0);
   CGContextStrokePath(g);
}

typedef struct { NSRect r; char t[28]; CGFloat size; double alpha; unsigned color; } Leg;
enum { L_LEFT, L_MID, L_RIGHT };
static const char *const kPageName[7] = {"SYNTHESIS", "AMPLIFICATION", "FILTER", "EFFECTS", "LFO 1", "LFO 2", "LFO 3"};

@interface PanelView : NSView {
   const clap_plugin_t *_p;
   XKeys _xk;
   XPanel _panel, _prev;
   BOOL _havePrev, _focus;
   NSRect _cap[XB_COUNT], _dial[XN_COUNT + 1], _led[XL_COUNT], _lcd, _bezel;
   NSRect _about;         /* the version and the size sign: a click opens the menu */
   BOOL _hot;             /* the pointer is on them */
   NSTrackingArea *_over;
   Leg _leg[MAX_LEG];
   int _nleg;
   uint8_t _shown[XB_COUNT];   /* what was drawn as held */
   int _mouseBtn, _dragKnob, _scrollKnob;
   int _pin, _pinOver;      /* the pin: the LFO in hand, -1 none, and what it points at (XPIN_NONE, a DATA ENTRY knob 0-7, XPIN_PTCH) */
   BOOL _pinLoose;          /* taken by a right-click: no button is down, and a press where it can point drops it */
   NSPoint _pinAt;
   NSTrackingArea *_moves;
   MtLfoRoute _routes[3];
   MxMotion _motion;
   NSPoint _routePoint;
   unsigned _routeHot;
   BOOL _showRoutes;
   double _lastY, _acc, _scrollAcc;
   BOOL _dragTurned;        /* the knob pressed has turned: its release is no click */
   BOOL _scrollHeld;
   int _dragStep, _scrollStep;   /* the step whose locks a twist made when it began (mx_ui_lock_step), -1 the kit's values; */
   BOOL _dragDead, _scrollDead;  /* and that has changed under it: the rest of the twist does nothing (checkHolds) */
   double _scrollLast;           /* when a scroll's last event came, on the ticks' clock: a wheel's notch after a rest begins another */
   int _sendLo, _sendHi;   /* Export SysEx's range, -1 none */        /* a scroll holds its knob (mx_ui_touch) until _scrollUntil on the ticks' clock */
   double _scrollUntil, _tickNow;
   id _refresh;
   id _escape;              /* the Esc key's monitor while the editor is in a window */
   double _redrawAt, _resizedAt;
   /* a window dragged by its edge (Bitwig): see holdEdges */
   NSRect _liveFrame, _liveLast;
   int _liveSides, _liveEdges;
   BOOL _liveSeen, _liveShift, _liveMid, _scrollFlip;
   double _turn[8];         /* where a list knob's disc on the screen is drawn turned to, easing to its place; -1 not yet */
   char _turnOf[8][12];     /* the knob it was */
   NSRect _meter[6];        /* the tracks' meters (meters:), right of their keys */
   NSRect _route[6];        /* where each track's sound comes from and goes (drawRoute:), between its name and its key */
   double _lfoFast[3], _lfoMoved[3], _lfoTick;   /* the LFO keys' graphs (drawLfo:): how fast each runs for its graph, 0-1; when its dot last moved */
   int32_t _lfoSeen[3];
   int8_t _lfoRnd[3][8];    /* RND's steps as last followed */
   uint64_t _lfoSig[3];     /* what each graph was last drawn from */
   double _mPeak[6][2], _mPow[6][2], _mAt, _mPowAt, _mHeardAt;
   BOOL _mClip[6][2];
   int _mDrawn[6][2][3];
}
- (instancetype)initWithPlugin:(const clap_plugin_t *)p;
- (void)takeKeys;
- (void)closeEditing;
- (void)startRefresh;
- (void)stopRefresh;
- (void)holdEdges;
- (void)resized;
- (int)draggedWidth:(BOOL)w height:(BOOL)h;
@end

@implementation PanelView

/* ---- layout, in the natural 1180 x 500 --------------------------------------------------------------------------------- */

- (void)leg:(const char *)t x:(CGFloat)x y:(CGFloat)y size:(CGFloat)size align:(int)al alpha:(double)alpha {
   if (_nleg >= MAX_LEG) return;
   Leg *l = &_leg[_nleg++];
   snprintf(l->t, sizeof l->t, "%s", t);
   l->size = size;
   l->alpha = alpha;
   l->color = TEXT;
   NSFont *f = mono(size, NSFontWeightMedium);
   const CGFloat w = (f ? [[NSString stringWithUTF8String:l->t] sizeWithAttributes:@{NSFontAttributeName: f}].width : size * 0.62 * strlen(t)) + 2;
   l->r = NSMakeRect(al == L_LEFT ? x : al == L_MID ? x - w / 2 : x - w, y, w, size + 3);
}
- (void)capB:(int)b x:(CGFloat)x y:(CGFloat)y w:(CGFloat)w h:(CGFloat)h { _cap[b] = NSMakeRect(x, y, w, h); }
- (void)knobN:(int)n cx:(CGFloat)cx cy:(CGFloat)cy { _dial[n] = NSMakeRect(cx - kDial, cy - kDial, 2 * kDial, 2 * kDial); }
- (void)ledL:(int)l x:(CGFloat)x y:(CGFloat)y w:(CGFloat)w h:(CGFloat)h { _led[l] = NSMakeRect(x, y, w, h); }
/* a button with its legend above and its FUNCTION legend below, both centred on it */
- (void)key:(int)b x:(CGFloat)x y:(CGFloat)y w:(CGFloat)w h:(CGFloat)h above:(const char *)a below:(const char *)s {
   [self capB:b x:x y:y w:w h:h];
   if (a) [self leg:a x:x + w / 2 y:y - 12 size:9 align:L_MID alpha:1];
   if (s) [self leg:s x:x + w / 2 y:y + h + 2 size:8 align:L_MID alpha:0.7];
}
- (void)layout {
   _nleg = 0;
   /* left column: 32 points narrower since 0.18.1, and everything up to the tracks so much further left, for the tracks'
      inputs and outputs (the user's) */
   /* Since 0.18.2 all of it, and KIT and PATTERN under it, starts on one line (the user's): the keys' left edges, the
      knob's name's (the knob stands over its name's middle) and the version's. */
   static const CGFloat kLeft = 20;
   _about = NSMakeRect(kLeft, 9, 106, 27);
   [self leg:"MASTER VOLUME" x:kLeft - 1 y:102 size:9 align:L_LEFT alpha:1];   /* a legend's rectangle is a point wider than its text each side */
   [self knobN:XN_MASTER cx:NSMidX(_leg[_nleg - 1].r) cy:102 - kDial - 4];   /* its name as close under it as the DATA ENTRY knobs' letters (0.18.3; 22 points further before, nearer TEMPO than the knob) */
   [self key:XB_TEMPO x:kLeft y:150 w:64 h:26 above:"TEMPO" below:"TAP"];
   [self ledL:XL_TEMPO x:kLeft + 74 y:159 w:8 h:8];
   [self key:XB_FUNCTION x:kLeft y:236 w:92 h:34 above:"FUNCTION" below:NULL];
   /* LCD, then LEVEL and DATA ENTRY */
   _bezel = NSMakeRect(134, 44, 400, 208);
   _lcd = NSMakeRect(142, 52, 384, 192);   /* 3 points a pixel */
   [self leg:"LEVEL" x:572 y:104 size:9 align:L_MID alpha:1];
   [self knobN:XN_LEVEL cx:572 cy:148];
   [self leg:"DATA ENTRY" x:731 y:30 size:9 align:L_MID alpha:1];
   for (int k = 0; k < 8; ++k) {
      const CGFloat cx = 638 + 62 * (k % 4), cy = 84 + 112 * (k / 4);
      [self knobN:XN_DATA_A + k cx:cx cy:cy];
      char c[2] = {(char)('A' + k), 0};
      [self leg:c x:cx y:cy + kDial + 4 size:9 align:L_MID alpha:0.8];
   }
   /* data pages */
   [self leg:"EDIT" x:930 y:14 size:9 align:L_MID alpha:0.8];
   for (int i = 0; i < 7; ++i) {   /* the LFOs' keys taller since 0.19.0, for their graphs (the user's); the four above closer together */
      const CGFloat y = i < 4 ? 34 + 22 * i : 124 + 36 * (i - 4), h = i < 4 ? 18 : 32;
      [self capB:XB_PAGE_SYN + i x:884 y:y w:94 h:h];
      [self ledL:XL_PAGE_SYN + i x:868 y:y + h / 2 - 4 w:8 h:8];
   }
   [self leg:"DATA PAGE" x:924 y:233 size:9 align:L_MID alpha:0.8];
   [self capB:XB_PAGE_PREV x:870 y:248 w:52 h:26];
   [self capB:XB_PAGE_NEXT x:926 y:248 w:52 h:26];
   /* tracks */
   for (int t = 0; t < 6; ++t) {
      const CGFloat y = 14 + 46 * t;
      char s[12];
      snprintf(s, sizeof s, "T%d", t + 1);
      /* the user's: where a track's sound comes from and goes (0.18.0), since 0.18.4 in the middle between the tracks'
         border and the LEDs, the LED and the name standing by the key */
      _route[t] = NSMakeRect(984, y + 3, 82, 30);
      [self ledL:XL_TRACK1 + t x:1068 y:y + 13 w:10 h:10];
      [self leg:s x:1082 y:y + 12 size:9 align:L_LEFT alpha:1];
      [self capB:XB_TRACK1 + t x:1100 y:y w:42 h:36];   /* 28 high until 0.8.1, taller for the meters (the user's) */
      _meter[t] = NSMakeRect(1149, y, 18, 36);   /* where the unit has MUTE: the user's (0.7.0) */
   }
   /* lower band, first row */
   [self key:XB_KIT x:kLeft y:308 w:56 h:26 above:"KIT/SONG" below:"GLOBAL"];
   [self key:XB_PATTERN x:kLeft y:362 w:56 h:26 above:"PATTERN/SONG" below:"POLY"];
   [self ledL:XL_PATTERN x:92 y:369 w:8 h:8];
   [self leg:"PATTERN" x:104 y:366 size:8 align:L_LEFT alpha:0.8];
   [self ledL:XL_SONG x:92 y:383 w:8 h:8];
   [self leg:"SONG" x:104 y:380 size:8 align:L_LEFT alpha:0.8];
   [self key:XB_YES x:176 y:308 w:56 h:26 above:"ENTER/YES" below:NULL];
   [self key:XB_NO x:176 y:362 w:56 h:26 above:"EXIT/NO" below:NULL];
   [self capB:XB_UP x:318 y:296 w:48 h:24];
   [self capB:XB_LEFT x:266 y:324 w:48 h:24];
   [self capB:XB_RIGHT x:370 y:324 w:48 h:24];
   [self capB:XB_DOWN x:318 y:352 w:48 h:24];
   [self key:XB_BANKGROUP x:462 y:308 w:56 h:26 above:"BANK GROUP" below:"MUTE MODE"];
   [self ledL:XL_BANK_AD x:462 y:372 w:8 h:8];
   [self leg:"A-D" x:473 y:369 size:8 align:L_LEFT alpha:0.8];
   [self ledL:XL_BANK_EH x:506 y:372 w:8 h:8];
   [self leg:"E-H" x:517 y:369 size:8 align:L_LEFT alpha:0.8];
   static const char *const bank[4] = {"A/E", "B/F", "C/G", "D/H"}, *const alt[4] = {"ARP", "TRANSP", "SWING", "SLIDE"};
   for (int i = 0; i < 4; ++i) [self key:XB_BANK_A + i x:544 + 62 * i y:308 w:54 h:26 above:bank[i] below:alt[i]];
   [self key:XB_REC x:812 y:308 w:56 h:26 above:"REC" below:"COPY"];
   [self ledL:XL_REC x:858 y:294 w:8 h:8];
   [self key:XB_PLAY x:880 y:308 w:56 h:26 above:"PLAY" below:"CLEAR"];
   [self key:XB_STOP x:948 y:308 w:56 h:26 above:"STOP" below:"PASTE"];
   [self ledL:XL_TRIGSEL_AMP x:1022 y:300 w:8 h:8];
   [self leg:"AMP" x:1034 y:297 size:8 align:L_LEFT alpha:0.8];
   [self ledL:XL_TRIGSEL_FILT x:1022 y:318 w:8 h:8];
   [self leg:"FILT" x:1034 y:315 size:8 align:L_LEFT alpha:0.8];
   [self ledL:XL_TRIGSEL_LFO x:1022 y:336 w:8 h:8];
   [self leg:"LFO" x:1034 y:333 size:8 align:L_LEFT alpha:0.8];
   [self key:XB_TRIGSEL x:1108 y:308 w:56 h:26 above:"TRIG SELECT" below:"MIDI SEQ"];
   /* lower band, the trigs */
   for (int i = 0; i < 16; ++i) {   /* what each one stands for is written on it and under it (drawPad:) */
      const CGFloat x = 16 + 72 * i;
      [self ledL:XL_TRIG1 + i x:x + 17 y:416 w:22 h:8];
      [self capB:XB_TRIG1 + i x:x + 9 y:433 w:38 h:38];   /* round (drawPad:) */
   }
   /* SCALE with its page LEDs, under REC and PLAY */
   [self key:XB_SCALE x:812 y:362 w:56 h:26 above:"SCALE" below:"SCALE SETUP"];
   static const char *const pg[4] = {"1:4", "2:4", "3:4", "4:4"};
   for (int i = 0; i < 4; ++i) {
      const CGFloat x = 890 + 56 * (i % 2), y = 362 + 14 * (i / 2);
      [self ledL:XL_SCALE1 + i x:x y:y + 2 w:8 h:8];
      [self leg:pg[i] x:x + 12 y:y size:8 align:L_LEFT alpha:0.8];
   }
}

/* What a test reads: the natural-coordinate rects, by XB_, XN_ and XL_ number, and of every legend. */
- (NSArray *)rects:(const NSRect *)r count:(int)n {
   NSMutableArray *a = [NSMutableArray new];
   for (int i = 0; i < n; ++i) [a addObject:[NSValue valueWithRect:r[i]]];
   return a;
}
- (NSArray *)caps { return [self rects:_cap count:XB_COUNT]; }
- (NSArray *)dials { return [self rects:_dial count:XN_COUNT + 1]; }
- (NSArray *)ledRects { return [self rects:_led count:XL_COUNT]; }
- (NSArray *)meterRects { return [self rects:_meter count:6]; }
- (NSArray *)routeRects { return [self rects:_route count:6]; }
- (NSArray *)meterLevels {   /* each track's left and right as drawn: the peak, the RMS (full scale 1) and the clip lamp */
   NSMutableArray *a = [NSMutableArray new];
   for (int t = 0; t < 6; ++t) for (int c = 0; c < 2; ++c) [a addObject:@[@(_mPeak[t][c]), @(sqrt(_mPow[t][c])), @(_mClip[t][c])]];
   return a;
}
- (NSData *)ledStates { return [NSData dataWithBytes:_panel.led length:sizeof _panel.led]; }
- (NSValue *)lcdRect { return [NSValue valueWithRect:_lcd]; }
- (NSValue *)aboutRect { return [NSValue valueWithRect:_about]; }
- (NSArray *)legends {
   NSMutableArray *a = [NSMutableArray new];
   for (int i = 0; i < _nleg; ++i) [a addObject:[NSValue valueWithRect:_leg[i].r]];
   return a;
}

/* ---- the view ---------------------------------------------------------------------------------------------------------- */

- (instancetype)initWithPlugin:(const clap_plugin_t *)p {
   if (!(self = [super initWithFrame:NSMakeRect(0, 0, MX_GUI_W, MX_GUI_H)])) return nil;
   _p = p;
   _mouseBtn = _dragKnob = _scrollKnob = _pin = _pinOver = _dragStep = _scrollStep = -1;
   _sendLo = _sendHi = -1;
   for (int k = 0; k < 8; ++k) _turn[k] = -1;
   mx_gui_default_width();   /* for the size sign */
   mt_gui_read_settings();   /* and whether precise values are hidden */
   [self layout];
   mx_ui_panel(_p, CACurrentMediaTime(), &_panel);
   [self followRoutes];
   return self;
}
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)resignFirstResponder { [self letKeysGo]; self.needsDisplay = YES; return [super resignFirstResponder]; }
- (BOOL)focused { return self.window.isKeyWindow && self.window.firstResponder == self; }

/* ---- drawing ----------------------------------------------------------------------------------------------------------- */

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
- (BOOL)wants:(NSRect)r { return [self needsToDrawRect:NSInsetRect(r, -4, -4)]; }
- (void)drawAll {
   CGContextRef g = NSGraphicsContext.currentContext.CGContext;
   [C(BG, 1) setFill];
   NSRectFill(self.bounds);
   fillRound(NSMakeRect(4, 4, 1172, 492), 6, C(PANEL, 1));
   strokeRound(NSMakeRect(4, 4, 1172, 492), 6, 1, C(LINE, 1));
   fillRound(NSInsetRect(_bezel, -4, -8), 4, C(DARK, 1));
   [C(LINE, 1) setFill];
   NSRectFill(NSMakeRect(5, 292, 1170, 1));
   NSRectFill(NSMakeRect(5, 413, 1170, 1));
   for (int i = 0; i < 4; ++i) NSRectFill(NSMakeRect((CGFloat[]){128, 540, 858, 982}[i], 8, 1, 280));
   for (int i = 0; i < 4; ++i) NSRectFill(NSMakeRect((CGFloat[]){160, 446, 797, 1010}[i], 296, 1, 112));
   for (int i = 0; i < _nleg; ++i)
      if ([self wants:_leg[i].r]) drawText(_leg[i].t, _leg[i].r, _leg[i].size, NSFontWeightMedium, C(_leg[i].color, _leg[i].alpha), NSTextAlignmentCenter);
   if ([self wants:_about]) [self drawAbout];
   if ([self wants:_bezel]) [self drawLcd:g];
   for (int n = 0; n <= XN_COUNT; ++n) if ([self wants:_dial[n]]) [self drawKnob:n context:g];
   for (int l = 0; l < XL_COUNT; ++l) if ([self wants:_led[l]]) [self drawLed:l context:g];
   for (int b = 0; b < XB_COUNT; ++b) if ([self wants:[self areaOf:b]]) [self drawCap:b];
   for (int t = 0; t < 6; ++t) if ([self wants:_meter[t]]) [self drawMeter:t context:g];
   for (int t = 0; t < 6; ++t) if ([self wants:_route[t]]) [self drawRoute:t];
   if (_showRoutes) [self drawLfoRoutes];
   if (_pin >= 0) [self drawPin:g];
   if ([self focused]) strokeRound(self.bounds, 0, 1, C(ACCENT, 0.55));
}
/* Barely there until the pointer is on them: the version with the commit it was built from, and the size. */
- (BOOL)sizeIsDefault { return percent(self.frame.size.width) == percent(defaultWidth); }   /* to the percent: a host may round the size */
- (NSString *)aboutText { return [NSString stringWithFormat:@"Mono Extra %s (%s)", _p->desc->version, MT_COMMIT]; }   /* the menu's first line */
- (NSString *)nameText { return [NSString stringWithFormat:@"Mono Extra %s", _p->desc->version]; }   /* the panel's: the commit reads in the menu (the user's, 0.18.1) */
- (NSString *)sizeText { return [self sizeIsDefault] ? @"DEFAULT SIZE" : [NSString stringWithFormat:@"SIZE %d%%", percent(self.frame.size.width)]; }
- (void)drawAbout {
   NSColor *c = C(_hot ? TEXT : MUTED, _hot ? 0.85 : 0.3);
   drawText([self nameText].UTF8String, NSMakeRect(_about.origin.x, _about.origin.y + 1, _about.size.width, 12), 9, NSFontWeightRegular, c, NSTextAlignmentLeft);
   drawText([self sizeText].UTF8String, NSMakeRect(_about.origin.x, _about.origin.y + 14, _about.size.width, 12), 9, NSFontWeightRegular, c, NSTextAlignmentLeft);
}
/* ---- the screen, in colour: what the front end drew (mono_extra_draw.h), painted in LCD pixels as units ------------------ */

static CGFloat S;     /* points an LCD pixel, and where the LCD's top left is: set by drawLcd */
static NSPoint O;
static NSPoint pt(double x, double y) { return NSMakePoint(O.x + x * S, O.y + y * S); }
static NSRect px(double x, double y, double w, double h) { return NSMakeRect(O.x + x * S, O.y + y * S, w * S, h * S); }
static NSFont *rounded(CGFloat size, NSFontWeight w) {   /* the screen's numbers */
   static NSMutableDictionary<NSNumber *, NSFont *> *kept;
   if (!kept) kept = [NSMutableDictionary new];
   NSNumber *key = @(size * 100 + w);
   NSFont *f = kept[key];
   if (f) return f;
   NSFont *base = [NSFont monospacedDigitSystemFontOfSize:size weight:w];
   NSFontDescriptor *d = [base.fontDescriptor fontDescriptorWithDesign:NSFontDescriptorSystemDesignRounded];
   if ((f = d ? [NSFont fontWithDescriptor:d size:size] : base) || (f = base)) kept[key] = f;
   return f;
}
static void say(NSString *t, NSFont *f, NSColor *c, NSPoint at, int align) {   /* at: the baseline's left, middle or right end (0, 1, 2) */
   if (!t.length || !f || !c) { if (!f || !c) textMissed = YES; return; }
   NSDictionary *a = @{NSFontAttributeName: f, NSForegroundColorAttributeName: c};
   const CGFloat w = align ? [t sizeWithAttributes:a].width : 0;
   [t drawAtPoint:NSMakePoint(at.x - w * align / 2, at.y - f.ascender) withAttributes:a];
}
static NSString *str(const char *s) {   /* with the unit's own letters, which are the codes after Z (no text of the panel has a bracket) */
   NSString *t = s ? [NSString stringWithUTF8String:s] ?: @"" : @"";
   if (s && (strchr(s, '[') || strchr(s, '\\') || strchr(s, ']')))
      t = [[[t stringByReplacingOccurrencesOfString:@"[" withString:@"Å"] stringByReplacingOccurrencesOfString:@"\\" withString:@"Ä"] stringByReplacingOccurrencesOfString:@"]" withString:@"Ö"];
   return t;
}

enum : unsigned { SCREEN = 0x0a0e12, TILE = 0x121920, TILE_OFF = 0x0d1217, CARD = 0x18202a, CARD_EDGE = 0x334050, INK = 0xdde5ee, ON = 0x07131b,
                  TRACK = 0x26303c, SOFT = 0x8b97a7, AMBER = 0xffb020, PLAYG = 0x32d74b, RECR = 0xff453a };
/* A part of the screen's colours: its paper, text, a lit area, text on that, lines, and what an inverted area becomes. */
typedef struct { unsigned paper, ink, surface, on, line, hi; } Look;
static const Look kLook[XC_COUNT] = {
   [XC_SCREEN] = {SCREEN, INK, ACCENT, ON, 0x55626f, ACCENT},
   [XC_WINDOW] = {CARD, INK, ACCENT, ON, 0x5d6b7b, ACCENT},
   [XC_MESSAGE] = {0x222b36, VALUE, 0xffc35a, ON, 0x66788a, 0xffc35a},
   [XC_SONG] = {SCREEN, INK, 0x5fe0a8, ON, 0x55626f, 0x5fe0a8},
   [XC_NOTE] = {0x0f161d, INK, 0xc4a3ff, ON, 0x55626f, 0xc4a3ff},
};
static const unsigned kPage[8] = {0x8fd3ff, 0xffb45e, 0xc4a3ff, 0x5fe0a8, 0xff8fc3, 0xff8fc3, 0xff8fc3, 0xffb45e};   /* SYN AMP FILT EFX LFO1-3, MIDI */
static unsigned familyColor(int m) {   /* GND, SWAVE, FM+, FX, VO, SID, DPRO */
   return m < 2 || m == 21 ? 0x9fb4c8 :   /* 21: GND GND */
       m < 5 ? 0x8fd3ff : m < 8 ? 0xc4a3ff : m < 15 ? 0x5fe0a8 : m == 15 ? 0xff8fc3 : m == 16 ? 0xffb45e : 0xffd76a;
}

/* An LCD font as text: each glyph in the middle of its cell, standing on its bottom row. */
typedef struct { int cell, rows, wide; NSFontWeight weight; } Face;
static Face faceOf(int font) {
   switch (font) {
   case XF_FONT_TINY: return (Face){4, 5, 3, NSFontWeightMedium};
   case XG_FONT_LABEL: return (Face){5, 5, 3, NSFontWeightSemibold};
   case XG_FONT_FAT: return (Face){5, 5, 4, NSFontWeightBold};
   case XF_FONT_BIG: return (Face){12, 14, 10, NSFontWeightBold};
   case XF_FONT_WIDE: return (Face){6, 5, 5, NSFontWeightBold};
   case XF_FONT_BOLD: return (Face){6, 7, 5, NSFontWeightBold};
   case XF_FONT_HUGE: return (Face){10, 9, 8, NSFontWeightHeavy};
   default: return (Face){6, 7, 5, NSFontWeightMedium};
   }
}
/* How tall a font's capitals are drawn: no wider than its cell lets them be, and a little lighter than the LCD's pixels,
 * which the unit's small fonts fill to the edge. */
static CGFloat faceSize(int font) {
   const Face f = faceOf(font);
   const int cell = font == XG_FONT_LABEL || font == XG_FONT_FAT ? 4 : f.cell;   /* a label's letters only stand further apart */
   const CGFloat small = font == XF_FONT_TINY || font == XG_FONT_LABEL || font == XG_FONT_FAT || font == XF_FONT_SMALL ? 0.80 : 0.86;
   return fmin(f.rows * S / 0.70, cell * S * small / 0.60);   /* SF Mono's capitals are 0.70 of its size, its glyphs 0.60 wide */
}
static NSString *glyphOf(unsigned char c, int font) {
   static NSString *const sym[] = {@"↑", @"↓", @"←", @"→", @"↕", @"♪", @"♯", @"♭", @"▶", @"‖", @"■", @"●", @"□", @"☒", @"█", @"▌", @"•", @"↻", @"•", @"M", @"∞", @"°"};
   if (c >= 0x80 && c - 0x80 < (int)(sizeof sym / sizeof *sym)) return sym[c - 0x80];
   if (c < 0x20 || c > 0x7e) return nil;
   if (c >= 0x5b && c <= 0x5d) return @[@"Å", @"Ä", @"Ö"][c - 0x5b];   /* the unit's own letters, the codes after Z in its names */
   if (font != XF_FONT_TINY && font != XG_FONT_LABEL && font != XG_FONT_FAT && font != XF_FONT_SMALL && c >= 'a' && c <= 'z') c -= 32;   /* these fonts have capitals only */
   return [NSString stringWithFormat:@"%c", c];
}
static void tri(NSRect r, int dir, NSColor *c, BOOL hollow) {   /* in r: 0 right, 1 left, 2 up, 3 down */
   NSBezierPath *p = [NSBezierPath bezierPath];
   const CGFloat x0 = NSMinX(r), x1 = NSMaxX(r), y0 = NSMinY(r), y1 = NSMaxY(r), mx = NSMidX(r), my = NSMidY(r);
   if (dir == 0) { [p moveToPoint:NSMakePoint(x0, y0)]; [p lineToPoint:NSMakePoint(x1, my)]; [p lineToPoint:NSMakePoint(x0, y1)]; }
   else if (dir == 1) { [p moveToPoint:NSMakePoint(x1, y0)]; [p lineToPoint:NSMakePoint(x0, my)]; [p lineToPoint:NSMakePoint(x1, y1)]; }
   else if (dir == 2) { [p moveToPoint:NSMakePoint(x0, y1)]; [p lineToPoint:NSMakePoint(mx, y0)]; [p lineToPoint:NSMakePoint(x1, y1)]; }
   else { [p moveToPoint:NSMakePoint(x0, y0)]; [p lineToPoint:NSMakePoint(mx, y1)]; [p lineToPoint:NSMakePoint(x1, y0)]; }
   [p closePath];
   p.lineJoinStyle = NSLineJoinStyleRound;
   if (hollow) { [c setStroke]; p.lineWidth = 1.2; [p stroke]; } else { [c setFill]; [p fill]; [c setStroke]; p.lineWidth = 0.8; [p stroke]; }
}
static void glyphs(const char *s, int font, double x, double y, NSColor *c) {
   const BOOL centred = (font & XG_CENTRED) != 0, bold = (font & XG_BOLD) != 0;
   font &= ~(XG_CENTRED | XG_BOLD);
   Face f = faceOf(font);
   if (bold) { f.weight = NSFontWeightHeavy; x += 0.5; }   /* the unit doubles it a pixel to the right */
   NSFont *nf = mono(faceSize(font), f.weight);
   if (!nf || !c) { textMissed = YES; return; }
   NSDictionary *a = @{NSFontAttributeName: nf, NSForegroundColorAttributeName: c};
   if (font == XG_FONT_LABEL) {   /* a menu's label: the word set whole, a little apart, in the middle of where the unit spaces it */
      NSString *w = str(s);
      const size_t n = strlen(s);
      const CGFloat plain = [w sizeWithAttributes:a].width, kern = n > 1 ? fmax(0, ((n * 5 - 2) * S * 0.86 - plain) / (n - 1)) : 0;   /* nearly as wide as the unit's */
      NSDictionary *k = @{NSFontAttributeName: nf, NSForegroundColorAttributeName: c, NSKernAttributeName: @(kern)};
      const CGFloat width = plain + kern * (n - 1);
      const NSPoint b = pt(x + (strlen(s) * 5 - 2) / 2.0, y + f.rows / 2.0);
      [w drawAtPoint:NSMakePoint(b.x - width / 2, b.y + nf.capHeight / 2 - nf.ascender) withAttributes:k];
      return;
   }
   const int n = (int)strlen(s);
   const double pitch = centred && font == XF_FONT_TINY ? f.cell * 0.9 : f.cell, from = x + (f.cell - pitch) * (n - 1) / 2.0;   /* centred tiny text a little closer, round its middle */
   for (int i = 0; s[i]; ++i) {
      const double gx = from + i * pitch;
      if ((unsigned char)s[i] == 0x7f) { tri(px(gx + 0.3, y + 0.2, 2.6, 4.6), 0, c, NO); continue; }   /* the arrow between a machine's family and name */
      if (s[i] == ' ') continue;
      NSString *g = glyphOf((unsigned char)s[i], font);
      if (!g) continue;
      const CGFloat w = [g sizeWithAttributes:a].width;
      const NSPoint b = pt(gx + f.wide / 2.0, y + f.rows / 2.0);   /* its capitals in the middle of the glyph's box, as frames and bars are drawn round it */
      [g drawAtPoint:NSMakePoint(b.x - w / 2, b.y + nf.capHeight / 2 - nf.ascender) withAttributes:a];
   }
}
static void ringPath(CGContextRef g, NSPoint c, CGFloat r, double f0, double f1) {   /* f: 0 at seven o'clock to 1 at five */
   CGContextBeginPath(g);
   CGContextAddArc(g, c.x, c.y, r, (120 + 300 * f0) * M_PI / 180, (120 + 300 * f1) * M_PI / 180, 0);
}
static void ringDot(CGContextRef g, NSPoint c, CGFloat r, double f, CGFloat radius, NSColor *color) {
   const double a = (120 + 300 * f) * M_PI / 180;
   CGContextSetFillColorWithColor(g, color.CGColor);
   CGContextFillEllipseInRect(g, CGRectMake(c.x + r * cos(a) - radius, c.y + r * sin(a) - radius, 2 * radius, 2 * radius));
}
static void layerArc(CGContextRef g, NSPoint mid, CGFloat r, double from, double to, CGFloat stop, NSColor *ink) {
   if (fabs(from - to) > 0.001) {
      ringPath(g, mid, r, fmin(from, to), fmax(from, to));
      CGContextSetStrokeColorWithColor(g, ink.CGColor);
      CGContextSetLineCap(g, kCGLineCapRound);
      CGContextSetLineWidth(g, 1.8);
      CGContextStrokePath(g);
   }
   ringDot(g, mid, r, to, stop, ink);
}
/* A dial: its track, the value's arc (from the top when bipolar) and a dot at the value. */
static void gauge(CGContextRef g, NSPoint c, CGFloat r, double f, BOOL bipolar, NSColor *track, NSColor *arc, NSColor *dot, CGFloat width) {
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextSetLineWidth(g, width);
   CGContextSetStrokeColorWithColor(g, track.CGColor);
   ringPath(g, c, r, 0, 1);
   CGContextStrokePath(g);
   CGContextSetStrokeColorWithColor(g, arc.CGColor);
   CGContextSetLineWidth(g, width + 0.4);
   if (fabs(f - (bipolar ? 0.5 : 0)) > 0.004) {
      ringPath(g, c, r, bipolar ? fmin(f, 0.5) : 0, bipolar ? fmax(f, 0.5) : f);
      CGContextStrokePath(g);
   }
   ringDot(g, c, r, f, width * 0.85, dot);
}
static void waveShape(CGContextRef g, NSRect r, int wave, NSColor *c, CGFloat width) {   /* an LFO's wave over a cycle, as xd_wave has it */
   CGContextBeginPath(g);
   const int n = 48;
   for (int i = 0; i <= n; ++i) {
      const double ph = i / (double)n;
      double v;
      switch (wave >> 1) {
      case 0: v = ph < 0.5 ? 2 * ph : 2 - 2 * ph; break;
      case 1: v = 1 - ph; break;
      case 2: v = ph < 0.5 ? 1 : 0; break;
      case 3: v = exp(-4 * ph); break;
      case 4: v = ph < 0.5 ? 2 * ph : 1; break;
      default: v = ((int)(ph * 12) * 37 + 11) % 9 / 8.0; break;
      }
      if (wave & 1 && wave < 10) v = 1 - v;
      const CGFloat x = NSMinX(r) + ph * r.size.width, y = NSMaxY(r) - v * r.size.height;
      if (i) CGContextAddLineToPoint(g, x, y); else CGContextMoveToPoint(g, x, y);
   }
   CGContextSetLineJoin(g, kCGLineJoinRound);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextSetLineWidth(g, width);
   CGContextSetStrokeColorWithColor(g, c.CGColor);
   CGContextStrokePath(g);
}
/* A list knob's disc (XG_BALL): a groove across it with a dot at the end it points to, turned to place p, 0 to 6 and
 * anything between while it turns: south-west, then 45 degrees on clockwise, as the unit draws it. A switch of two has its
 * 0 and 1 written beside it, one of three a tick over it; both mark the ends of its travel. */
static void disc(CGContextRef g, NSPoint c, CGFloat r, double place, int flags, NSColor *col, NSColor *face, NSColor *dot) {
   CGContextSaveGState(g);
   CGContextSetFillColorWithColor(g, [col colorWithAlphaComponent:0.13].CGColor);
   CGContextFillEllipseInRect(g, CGRectMake(c.x - r, c.y - r, 2 * r, 2 * r));
   CGContextSetStrokeColorWithColor(g, col.CGColor);
   CGContextSetLineWidth(g, 1.5);
   CGContextStrokeEllipseInRect(g, CGRectMake(c.x - r + 0.75, c.y - r + 0.75, 2 * r - 1.5, 2 * r - 1.5));
   CGContextTranslateCTM(g, c.x, c.y);
   CGContextRotateCTM(g, (135 + 45 * place) * M_PI / 180);   /* from pointing right, the way +x goes, to south-west at place 0 */
   const CGFloat len = r * 0.72, half = r * 0.24;
   CGPathRef groove = CGPathCreateWithRoundedRect(CGRectMake(-len, -half, 2 * len, 2 * half), half, half, NULL);
   CGContextAddPath(g, groove);
   CGContextSetFillColorWithColor(g, face.CGColor);
   CGContextFillPath(g);
   CGContextAddPath(g, groove);
   CGContextSetLineWidth(g, 1.3);
   CGContextStrokePath(g);
   CGPathRelease(groove);
   CGContextSetFillColorWithColor(g, dot.CGColor);
   CGContextFillEllipseInRect(g, CGRectMake(len - half * 1.55, -half * 0.75, half * 1.5, half * 1.5));
   CGContextRestoreGState(g);
   if (flags & (XG_BALL_01 | XG_BALL_TICK)) {
      const CGFloat ends = flags & XG_BALL_01 ? 1.25 : 1.05;   /* the travel's ends, low on either side */
      CGContextSetFillColorWithColor(g, [col colorWithAlphaComponent:0.75].CGColor);
      for (int i = -1; i <= 1; i += 2) CGContextFillEllipseInRect(g, CGRectMake(c.x + i * ends * r - 1.4, c.y + r * 0.98 - 1.4, 2.8, 2.8));
   }
   if (flags & XG_BALL_TICK) { CGContextSetFillColorWithColor(g, col.CGColor); CGContextFillRect(g, CGRectMake(c.x - 0.7, c.y - r * 1.48, 1.4, r * 0.34)); }
   if (flags & XG_BALL_01) {
      NSFont *f = mono(r * 0.56, NSFontWeightBold);
      say(@"0", f, col, NSMakePoint(c.x - r * 1.36, c.y - r * 0.86), 1);
      say(@"1", f, col, NSMakePoint(c.x + r * 1.36, c.y - r * 0.86), 1);
   }
}
static void sheet(CGContextRef g, NSRect r, BOOL marked, NSColor *c) {   /* a list */
   strokeRound(NSInsetRect(r, 0.5, 0.5), 2.5, 1.3, c);
   [c setFill];
   for (int i = 0; i < 3; ++i) NSRectFill(NSMakeRect(NSMinX(r) + r.size.width * 0.38, NSMinY(r) + r.size.height * (0.3 + 0.2 * i), r.size.width * 0.44, 1.2));
   CGContextFillEllipseInRect(g, CGRectMake(NSMinX(r) + r.size.width * 0.17, NSMinY(r) + r.size.height * (marked ? 0.48 : 0.26), 2.6, 2.6));
}

/* ---- what the windows are made of (XG_TILE and after): words set whole, not a glyph a cell as the LCD's texts ---- */
enum : unsigned { WELL = 0x111820, WELL_EDGE = 0x2a3644, KEYCAP = 0x222d3a, KEY_EDGE = 0x3d4957, HEAD_TOP = 0x26364a, HEAD_FOOT = 0x1b2633, RING = 0xf4f8fc, FAINT = 0x5f6c7c };
static const unsigned kTileTint[] = {[XJ_LOAD] = 0x5fe0a8, [XJ_SAVE] = 0xffb45e, [XJ_MULTI] = 0xc4a3ff, [XJ_EDIT] = 0x8fd3ff, [XJ_ASSIGN] = 0xff8fc3, [XJ_TRIG] = 0xffd76a,
                                     [XJ_CLEAR] = 0xff7b6e, [XJ_AUDIO] = 0x5fe0a8, [XJ_CONTROL] = 0xffb45e, [XJ_SEQ] = 0xc4a3ff};
/* A word with its capitals' middle on a tiny text's (five rows from y), its left, middle or right end at x (LCD pixels);
 * kern: points between letters. Returns its width in LCD pixels. */
static double word(NSString *t, double x, double y, CGFloat size, NSFontWeight w, NSColor *c, int align, CGFloat kern) {
   NSFont *f = mono(size, w);
   if (!f || !c) { textMissed = YES; return 0; }
   if (!t.length) return 0;
   NSDictionary *a = @{NSFontAttributeName: f, NSForegroundColorAttributeName: c, NSKernAttributeName: @(kern)};
   const CGFloat width = [t sizeWithAttributes:a].width - kern;
   const NSPoint b = pt(x, y + 2.5);
   [t drawAtPoint:NSMakePoint(b.x - width * align / 2, b.y + f.capHeight / 2 - f.ascender) withAttributes:a];
   return width / S;
}
/* A switch: a track with its knob at the right when on, in r. */
static void toggle(CGContextRef g, NSRect r, BOOL on, NSColor *track, NSColor *knob) {
   fillRound(r, r.size.height / 2, track);
   const CGFloat d = r.size.height - 2.4;
   [knob setFill];
   CGContextFillEllipseInRect(g, CGRectMake(on ? NSMaxX(r) - d - 1.2 : NSMinX(r) + 1.2, NSMinY(r) + 1.2, d, d));
}

- (NSColor *)lit:(const Look *)L kind:(int)kind flip:(int)flip {   /* kind 0 text, 1 an area, 2 a line */
   return C(flip ? L->hi : kind == 1 ? L->surface : L->ink, 1);
}
- (NSColor *)unlit:(const Look *)L kind:(int)kind flip:(int)flip { return C(flip || kind == 0 ? L->on : L->paper, 1); }
- (NSColor *)ink:(const XGOp *)o kind:(int)kind flip:(int)flip {
   const Look *L = &kLook[o->role < XC_COUNT ? o->role : 0];
   return (o->ink ^ flip) ? [self lit:L kind:kind flip:flip] : [self unlit:L kind:kind flip:flip];
}
/* The pictures the front end draws a pixel at a time, drawn here as lines: in r (the unit's picture's box), in c. */
- (void)icon:(int)which in:(NSRect)r color:(NSColor *)c context:(CGContextRef)g {
   const CGFloat u = r.size.height / 14;   /* a unit: the KIT menu's pictures are 16 x 14 pixels */
   const CGFloat x0 = NSMinX(r), y0 = NSMinY(r);
   CGPoint (^P)(double, double) = ^CGPoint(double x, double y) { return CGPointMake(x0 + x * u, y0 + y * u); };
   CGContextSaveGState(g);
   CGContextSetStrokeColorWithColor(g, c.CGColor);
   CGContextSetFillColorWithColor(g, c.CGColor);
   CGContextSetLineWidth(g, 1.6);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextSetLineJoin(g, kCGLineJoinRound);
   CGMutablePathRef path = CGPathCreateMutable();
   void (^line)(double, double, double, double) = ^(double ax, double ay, double bx, double by) { CGPathMoveToPoint(path, NULL, P(ax, ay).x, P(ax, ay).y); CGPathAddLineToPoint(path, NULL, P(bx, by).x, P(bx, by).y); };
   void (^box)(double, double, double, double, double) = ^(double x, double y, double w, double h, double rad) {
      CGPathAddRoundedRect(path, NULL, CGRectMake(P(x, y).x, P(x, y).y, w * u, h * u), rad * u, rad * u);
   };
   switch (which) {
   case XJ_LOAD: case XJ_SAVE: {   /* a tray, and an arrow into it or out of it */
      CGPathMoveToPoint(path, NULL, P(2.5, 8.5).x, P(2.5, 8.5).y);
      CGPathAddLineToPoint(path, NULL, P(2.5, 12).x, P(2.5, 12).y);
      CGPathAddLineToPoint(path, NULL, P(13.5, 12).x, P(13.5, 12).y);
      CGPathAddLineToPoint(path, NULL, P(13.5, 8.5).x, P(13.5, 8.5).y);
      const BOOL in = which == XJ_LOAD;
      line(8, 1.5, 8, 9.2);
      line(5, in ? 6.4 : 4.5, 8, in ? 9.4 : 1.5);
      line(11, in ? 6.4 : 4.5, 8, in ? 9.4 : 1.5);
      break;
   }
   case XJ_MULTI:   /* three sheets, one behind another */
      for (int i = 2; i >= 0; --i) {
         CGMutablePathRef sh = CGPathCreateMutable();
         CGPathAddRoundedRect(sh, NULL, CGRectMake(P(1.5 + 2.6 * i, 5.5 - 2.4 * i).x, P(1.5 + 2.6 * i, 5.5 - 2.4 * i).y, 8.6 * u, 7 * u), 1.4 * u, 1.4 * u);
         CGContextAddPath(g, sh);
         CGContextSetFillColorWithColor(g, C(CARD, 1).CGColor);
         CGContextFillPath(g);
         CGContextAddPath(g, sh);
         CGContextSetStrokeColorWithColor(g, [c colorWithAlphaComponent:c.alphaComponent * (i == 0 ? 1 : i == 1 ? 0.7 : 0.45)].CGColor);
         CGContextStrokePath(g);
         CGPathRelease(sh);
      }
      CGContextSetStrokeColorWithColor(g, c.CGColor);
      break;
   case XJ_EDIT:   /* a table */
      box(2, 1.5, 12, 11, 1.8);
      line(2, 4.6, 14, 4.6); line(2, 7.6, 14, 7.6); line(2, 10.4, 14, 10.4); line(5.8, 1.5, 5.8, 12.5);
      break;
   case XJ_ASSIGN: {   /* a knob, an arc of what it moves round it */
      const CGPoint m = P(7, 7.5);
      CGPathAddEllipseInRect(path, NULL, CGRectMake(m.x - 3.6 * u, m.y - 3.6 * u, 7.2 * u, 7.2 * u));
      line(7, 7.5, 5.2, 5.3);
      CGPathAddArc(path, NULL, m.x, m.y, 6 * u, (200) * M_PI / 180, (330) * M_PI / 180, false);
      CGPathMoveToPoint(path, NULL, P(14.2, 3).x, P(14.2, 3).y);
      CGPathAddLineToPoint(path, NULL, P(14.2, 6).x, P(14.2, 6).y);
      line(12.7, 4.5, 15.7, 4.5);
      line(12.7, 11, 15.7, 11);
      break;
   }
   case XJ_TRIG:   /* a pulse */
      CGPathMoveToPoint(path, NULL, P(1, 11.5).x, P(1, 11.5).y);
      CGPathAddLineToPoint(path, NULL, P(5, 11.5).x, P(5, 11.5).y);
      CGPathAddLineToPoint(path, NULL, P(5, 2.5).x, P(5, 2.5).y);
      CGPathAddLineToPoint(path, NULL, P(11, 2.5).x, P(11, 2.5).y);
      CGPathAddLineToPoint(path, NULL, P(11, 11.5).x, P(11, 11.5).y);
      CGPathAddLineToPoint(path, NULL, P(15, 11.5).x, P(15, 11.5).y);
      break;
   case XJ_CLEAR:   /* an empty sheet, its corner turned */
      CGPathMoveToPoint(path, NULL, P(4, 1.5).x, P(4, 1.5).y);
      CGPathAddLineToPoint(path, NULL, P(9.5, 1.5).x, P(9.5, 1.5).y);
      CGPathAddLineToPoint(path, NULL, P(12.5, 4.5).x, P(12.5, 4.5).y);
      CGPathAddLineToPoint(path, NULL, P(12.5, 12.5).x, P(12.5, 12.5).y);
      CGPathAddLineToPoint(path, NULL, P(4, 12.5).x, P(4, 12.5).y);
      CGPathCloseSubpath(path);
      line(9.5, 1.5, 9.5, 4.5); line(9.5, 4.5, 12.5, 4.5);
      break;
   case XJ_VELOCITY: {   /* a key struck: an arrow down onto it */
      const CGFloat cx = NSMidX(r);
      CGPathMoveToPoint(path, NULL, cx, y0 + 0.8 * u); CGPathAddLineToPoint(path, NULL, cx, y0 + 9.6 * u);
      CGPathMoveToPoint(path, NULL, cx - 3 * u, y0 + 6.8 * u); CGPathAddLineToPoint(path, NULL, cx, y0 + 9.8 * u); CGPathAddLineToPoint(path, NULL, cx + 3 * u, y0 + 6.8 * u);
      CGPathAddRoundedRect(path, NULL, CGRectMake(cx - 6 * u, y0 + 11.6 * u, 12 * u, 1.6 * u), 0.8 * u, 0.8 * u);
      break;
   }
   case XJ_KEYS: {   /* an octave of a keyboard: seven white keys, the five black ones cut into them, the key played lit */
      const CGFloat w = r.size.width - 2, kw = w / 7, gap = fmax(1, kw * 0.09);
      const CGRect k = CGRectMake(NSMidX(r) - w / 2, y0 + 1.2 * u, w, r.size.height - 2.2 * u);
      CGContextSaveGState(g);
      CGPathRef edge = CGPathCreateWithRoundedRect(k, 3, 3, NULL);
      CGContextAddPath(g, edge);
      CGContextClip(g);
      CGPathRelease(edge);
      for (int i = 0; i < 7; ++i) {
         CGContextSetFillColorWithColor(g, (i == 4 ? C(ACCENT, c.alphaComponent) : c).CGColor);
         CGContextFillRect(g, CGRectMake(k.origin.x + i * kw + (i ? gap / 2 : 0), k.origin.y, kw - (i && i < 6 ? gap : gap / 2), k.size.height));
      }
      CGContextSetFillColorWithColor(g, C(CARD, 1).CGColor);
      for (int i = 0; i < 6; ++i) if (i != 2) {   /* none between E and F */
         CGPathRef bk = CGPathCreateWithRoundedRect(CGRectMake(k.origin.x + (i + 1) * kw - kw * 0.31, k.origin.y - 4, kw * 0.62, k.size.height * 0.6 + 4), 1.6, 1.6, NULL);
         CGContextAddPath(g, bk);
         CGContextFillPath(g);
         CGPathRelease(bk);
      }
      CGContextRestoreGState(g);
      break;
   }
   case XJ_ENVELOPE:   /* attack, decay, sustain, release */
      CGPathMoveToPoint(path, NULL, NSMinX(r), NSMaxY(r) - 1);
      CGPathAddLineToPoint(path, NULL, NSMinX(r) + r.size.width * 0.24, NSMinY(r) + 2);
      CGPathAddLineToPoint(path, NULL, NSMinX(r) + r.size.width * 0.48, NSMinY(r) + r.size.height * 0.55);
      CGPathAddLineToPoint(path, NULL, NSMinX(r) + r.size.width * 0.72, NSMinY(r) + r.size.height * 0.55);
      CGPathAddLineToPoint(path, NULL, NSMaxX(r), NSMaxY(r) - 1);
      break;
   case XJ_AUDIO:   /* a wave */
      CGPathMoveToPoint(path, NULL, P(1.5, 7).x, P(1.5, 7).y);
      CGPathAddCurveToPoint(path, NULL, P(4, -3).x, P(4, -3).y, P(6, -3).x, P(6, -3).y, P(8, 7).x, P(8, 7).y);
      CGPathAddCurveToPoint(path, NULL, P(10, 17).x, P(10, 17).y, P(12, 17).x, P(12, 17).y, P(14.5, 7).x, P(14.5, 7).y);
      break;
   case XJ_CONTROL:   /* three faders */
      for (int i = 0; i < 3; ++i) {
         const double fx = 3.5 + 4.5 * i, fy = (double[]){4, 9, 6}[i];
         line(fx, 1.5, fx, 12.5);
         CGContextFillRect(g, CGRectMake(P(fx - 1.7, fy - 1.3).x, P(fx - 1.7, fy - 1.3).y, 3.4 * u, 2.6 * u));
      }
      break;
   case XJ_SEQ:   /* steps, some with a trig */
      for (int i = 0; i < 8; ++i) {
         const CGRect k = CGRectMake(P(1.2 + 3.6 * (i & 3), i < 4 ? 2.2 : 8).x, P(0, i < 4 ? 2.2 : 8).y, 2.8 * u, 3.8 * u);
         if (0x99 >> i & 1) CGContextFillRect(g, k); else CGPathAddRect(path, NULL, k);
      }
      break;
   case XJ_CHIP: {   /* the unit's processor: a chip with its pins */
      const CGRect k = CGRectInset(r, r.size.width * 0.2, r.size.height * 0.2);
      CGPathAddRoundedRect(path, NULL, k, 4, 4);
      for (int i = 0; i < 5; ++i) {
         const CGFloat x = k.origin.x + k.size.width * (i + 0.5) / 5, y = k.origin.y + k.size.height * (i + 0.5) / 5;
         CGPathMoveToPoint(path, NULL, x, k.origin.y); CGPathAddLineToPoint(path, NULL, x, NSMinY(r) + 2);
         CGPathMoveToPoint(path, NULL, x, CGRectGetMaxY(k)); CGPathAddLineToPoint(path, NULL, x, NSMaxY(r) - 2);
         CGPathMoveToPoint(path, NULL, k.origin.x, y); CGPathAddLineToPoint(path, NULL, NSMinX(r) + 2, y);
         CGPathMoveToPoint(path, NULL, CGRectGetMaxX(k), y); CGPathAddLineToPoint(path, NULL, NSMaxX(r) - 2, y);
      }
      CGContextAddPath(g, path);
      CGContextStrokePath(g);
      CGPathRelease(path);
      say(@"MX", mono(k.size.height * 0.36, NSFontWeightBold), c, NSMakePoint(CGRectGetMidX(k), CGRectGetMidY(k) + k.size.height * 0.13), 1);
      CGContextRestoreGState(g);
      return;
   }
   default:
      if (which >= XJ_STICK) {   /* the joystick from above: its ways out of the middle, the tab's own full */
         const CGFloat s = r.size.height / 19, cx = NSMidX(r), cy = NSMidY(r);
         static const int way[4][2] = {{1, 0}, {-1, 0}, {0, -1}, {0, 1}};
         CGPathAddEllipseInRect(path, NULL, CGRectMake(cx - 3 * s, cy - 3 * s, 6 * s, 6 * s));
         CGContextFillEllipseInRect(g, CGRectMake(cx - s, cy - s, 2 * s, 2 * s));
         for (int i = 0; i < 4; ++i) {
            const CGFloat dx = way[i][0] * s, dy = way[i][1] * s;
            CGMutablePathRef head = CGPathCreateMutable();
            CGPathMoveToPoint(head, NULL, cx + 9.5 * dx, cy + 9.5 * dy);
            CGPathAddLineToPoint(head, NULL, cx + 6.5 * dx - 2.6 * dy, cy + 6.5 * dy - 2.6 * dx);
            CGPathAddLineToPoint(head, NULL, cx + 6.5 * dx + 2.6 * dy, cy + 6.5 * dy + 2.6 * dx);
            CGPathCloseSubpath(head);
            if (which >> i & 1) { CGContextAddPath(g, head); CGContextFillPath(g); CGPathMoveToPoint(path, NULL, cx + 4.3 * dx, cy + 4.3 * dy); CGPathAddLineToPoint(path, NULL, cx + 6.5 * dx, cy + 6.5 * dy); }
            else { CGContextSaveGState(g); CGContextSetLineWidth(g, 1); CGContextSetAlpha(g, 0.55); CGContextAddPath(g, head); CGContextStrokePath(g); CGContextRestoreGState(g); }
            CGPathRelease(head);
         }
      }
      break;
   }
   CGContextAddPath(g, path);
   CGContextStrokePath(g);
   CGPathRelease(path);
   CGContextRestoreGState(g);
}
- (void)paintOp:(const XGOp *)o flip:(int)flip context:(CGContextRef)g {
   const XGraph *G = &_panel.g;
   const Look *L = &kLook[o->role < XC_COUNT ? o->role : 0];
   const char *t = o->text < XG_CHARS ? G->text + o->text : "";
   const int e = o->ink ^ flip;
   switch (o->op) {
   case XG_FILL:
      if (!e) { [[self unlit:L kind:1 flip:flip] setFill]; NSRectFill(px(o->x, o->y, o->w, o->h)); }
      else if (o->w >= 2 && o->h >= 2) fillRound(px(o->x, o->y, o->w, o->h), fmin(6, fmin(o->w, o->h) * S / 2), [self lit:L kind:1 flip:flip]);
      else if (o->w == 1 && o->h == 1) { [[self lit:L kind:2 flip:flip] setFill]; CGContextFillEllipseInRect(g, NSInsetRect(px(o->x, o->y, 1, 1), 0.5, 0.5)); }
      else fillRound(o->w == 1 ? NSInsetRect(px(o->x, o->y, 1, o->h), S * 0.22, 0) : NSInsetRect(px(o->x, o->y, o->w, 1), 0, S * 0.22), S * 0.28, [self lit:L kind:2 flip:flip]);
      break;
   case XG_FRAME:
      strokeRound(NSInsetRect(px(o->x, o->y, o->w, o->h), S * 0.25, S * 0.25), S * 0.9, 1.3, e ? C(flip ? L->on : L->line, 1) : C(flip ? L->hi : L->paper, 1));
      break;
   case XG_LINE: {
      CGContextSetStrokeColorWithColor(g, [self ink:o kind:2 flip:flip].CGColor);
      CGContextSetLineWidth(g, 1.5);
      CGContextSetLineCap(g, kCGLineCapRound);
      const NSPoint a = pt(o->x + 0.5, o->y + 0.5), b = pt(o->w + 0.5, o->h + 0.5);
      CGContextBeginPath(g);
      CGContextMoveToPoint(g, a.x, a.y);
      CGContextAddLineToPoint(g, b.x, b.y);
      CGContextStrokePath(g);
      break;
   }
   case XG_TEXT: {   /* font with XG_CENTRED; a: a data page's colour */
      NSColor *c = e && !flip && o->a >= 1 && o->a <= 8 ? C(kPage[o->a - 1], 1) : [self ink:o kind:0 flip:flip];
      const int font = o->font & ~(XG_CENTRED | XG_BOLD), n = (int)strlen(t);
      BOOL plain = o->role == XC_WINDOW && (font == XF_FONT_TINY || font == XG_FONT_LABEL);   /* a window's small texts are words set whole, as its other parts */
      for (int i = 0; plain && t[i]; ++i) if ((unsigned char)t[i] >= 0x7f) plain = NO;
      if (!plain) { glyphs(t, o->font, o->x, o->y, c); break; }
      const BOOL mid = (o->font & XG_CENTRED) != 0;
      word(str(t), mid ? o->x + (font == XF_FONT_TINY ? n * 4 - 1 : n * 5 - 2) / 2.0 : o->x, o->y, S * 4.9, o->font & XG_BOLD ? NSFontWeightBold : NSFontWeightMedium, c, mid, 0.5);
      break;
   }
   case XG_DOTS: {
      [C(flip ? L->on : L->line, flip ? 0.8 : 0.45) setFill];
      NSRectFill(o->y == o->h ? NSMakeRect(pt(o->x, 0).x, pt(0, o->y + 0.5).y - 0.5, (o->w - o->x + 1) * S, 1) : NSMakeRect(pt(o->x + 0.5, 0).x - 0.5, pt(0, o->y).y, 1, (o->h - o->y + 1) * S));
      break;
   }
   case XG_DIAL:
      gauge(g, pt(o->x + 0.5, o->y + 0.5), 4.6 * S, o->a / 12700.0, o->font == 2, C(flip ? L->on : TRACK, flip ? 0.5 : 1), C(flip ? L->on : L->surface, 1), C(flip ? L->on : VALUE, 1), 2.2);
      if (o->font) {   /* its number in the middle, as the main screen's dials have */
         const int v = (int)lround(o->a / 100.0) - (o->font == 2 ? 64 : 0);
         say([NSString stringWithFormat:o->font == 2 && v ? @"%+d" : @"%d", v], rounded(S * 3.1, NSFontWeightSemibold), C(flip ? L->on : VALUE, 1), NSMakePoint(pt(o->x + 0.5, 0).x, pt(0, o->y + 0.5).y + S * 1.1), 1);
      }
      break;
   case XG_RING: { [C(flip ? L->on : L->ink, 1) setStroke]; NSBezierPath *p = [NSBezierPath bezierPathWithOvalInRect:NSInsetRect(px(o->x - 5, o->y - 5, 11, 11), S * 0.5, S * 0.5)]; p.lineWidth = 1.4; [p stroke]; break; }
   case XG_BALL: disc(g, pt(o->x + 0.5, o->y + 0.5), 5 * S, o->a & 7, o->a, C(flip ? L->on : L->surface, 1), C(flip ? L->hi : L->paper, 1), C(flip ? L->on : VALUE, 1)); break;
   case XG_SHEET: sheet(g, px(o->x, o->y, 11, 11), o->a != 0, C(flip ? L->on : L->surface, 1)); break;
   case XG_WAVE: waveShape(g, px(o->x + 0.5, o->y + 0.5, 12, 8), o->a, C(flip ? L->on : L->surface, 1), 1.8); break;
   case XG_SIGN: {
      const NSRect r = px(o->x, o->y, 5, 5);
      if (o->a == XS_STOP) fillRound(NSInsetRect(r, 1, 1), 2, C(flip ? L->on : L->ink, 1));
      else if (o->a == XS_PLAY) tri(NSInsetRect(r, 1, 0.5), 0, C(flip ? L->on : PLAYG, 1), NO);
      else if (o->a == XS_PAUSE) { fillRound(NSMakeRect(NSMinX(r) + 1, NSMinY(r) + 1, r.size.width * 0.32, r.size.height - 2), 1.2, C(flip ? L->on : L->ink, 1));
                                   fillRound(NSMakeRect(NSMaxX(r) - 1 - r.size.width * 0.32, NSMinY(r) + 1, r.size.width * 0.32, r.size.height - 2), 1.2, C(flip ? L->on : L->ink, 1)); }
      else { [C(flip ? L->on : RECR, 1) setFill]; CGContextFillEllipseInRect(g, NSInsetRect(r, 0.5, 0.5)); }
      break;
   }
   case XG_HELP: {   /* the controls a window takes, as small keys and knobs */
      NSColor *c = C(flip ? L->on : SOFT, 1);
      const NSRect r = px(o->x, o->y, 5, 5);
      if (o->a == XI_LEVEL) { [c setStroke]; NSBezierPath *p = [NSBezierPath bezierPathWithOvalInRect:NSInsetRect(r, 1, 1)]; p.lineWidth = 1.3; [p stroke]; [c setFill]; NSRectFill(NSMakeRect(NSMidX(r) - 0.6, NSMinY(r) + 2, 1.2, r.size.height / 2 - 1)); }
      else if (o->a == XI_ARROWS) for (int i = 0; i < 4; ++i) fillRound(px(o->x + (i == 0 ? 2 : 2 * (i - 1)), o->y + (i ? 3 : 0), 1.7, 1.7), 1.2, c);
      else if (o->a == XI_FUNCTION) { strokeRound(NSInsetRect(r, 0.5, 0.5), 2, 1.2, c); say(@"F", mono(S * 2.6, NSFontWeightBold), c, NSMakePoint(NSMidX(r), NSMaxY(r) - S * 1.2), 1); }
      else if (o->a == XI_TRIGS) for (int i = 0; i < 3; ++i) fillRound(px(o->x + 3 * i, o->y + 2, 2, 3), 1.2, c);
      else for (int i = 0; i < 8; ++i) { [c setFill]; CGContextFillEllipseInRect(g, CGRectMake(pt(o->x + 2 * (i & 3) + 0.5, 0).x - 1.3, pt(0, o->y + 1.5 + 2 * (i >> 2)).y - 1.3, 2.6, 2.6)); }
      break;
   }
   case XG_WINDOW: {
      const NSRect r = px(o->x, o->y, o->w, o->h);
      if (flip) { [C(L->hi, 1) setFill]; NSRectFill(r); break; }
      const CGFloat rad = o->a == 3 ? 5 : 7;
      CGContextSaveGState(g);
      CGContextSetShadowWithColor(g, CGSizeMake(0, -4), 14, C(0x000000, 0.7).CGColor);
      fillRound(r, rad, C(CARD, 1));
      CGContextRestoreGState(g);
      if (o->a) {   /* a bar across its top: what the window is at the left, which track or where it stands at the right */
         const double bar = o->a == 1 ? 9 : o->a == 3 ? 8 : 7, mid = o->y + bar / 2 - 2.5;
         CGContextSaveGState(g);
         [[NSBezierPath bezierPathWithRoundedRect:r xRadius:rad yRadius:rad] addClip];
         [[[NSGradient alloc] initWithStartingColor:C(HEAD_TOP, 1) endingColor:C(HEAD_FOOT, 1)] drawInRect:px(o->x, o->y, o->w, bar) angle:90];
         [C(L->surface, 0.55) setFill];
         NSRectFill(NSMakeRect(NSMinX(r), pt(0, o->y + bar).y - 1, r.size.width, 1));
         CGContextRestoreGState(g);
         NSString *title = str(t), *where = nil, *badge = nil;
         const NSRange tab = [title rangeOfString:@"\t"], last = [title rangeOfString:@" " options:NSBackwardsSearch];
         if (tab.location != NSNotFound) { where = [title substringFromIndex:tab.location + 1]; title = [title substringToIndex:tab.location]; }
         else if (last.location != NSNotFound && [[title substringFromIndex:last.location] containsString:@":"]) {   /* "TRACK:1", or a song's bar and beat */
            badge = [title substringFromIndex:last.location + 1];
            title = [title substringToIndex:last.location];
         }
         fillRound(px(o->x + 2.6, o->y + bar / 2 - 1.6, 1, 3.2), S * 0.5, C(L->surface, 1));
         const CGFloat size = S * (o->a == 2 ? 4.2 : 4.5);
         double at = o->x + 5.2 + word(title, o->x + 5.2, mid, size, NSFontWeightBold, C(L->surface, 1), 0, 1.2);
         if (where) {   /* a page's leaf: after an arrow, in the text's colour */
            tri(px(at + 2.2, mid + 1.1, 1.6, 2.8), 0, C(SOFT, 1), NO);
            word(where, at + 5.6, mid, size, NSFontWeightSemibold, C(INK, 1), 0, 1.2);
         }
         if ([badge hasPrefix:@"TRACK:"]) {   /* the track as on its key */
            const NSRect k = px(o->x + o->w - 13, o->y + bar / 2 - 2.4, 10.5, 4.8);
            fillRound(k, k.size.height / 2, C(L->surface, 1));
            word([@"T" stringByAppendingString:[badge substringFromIndex:6]], o->x + o->w - 7.75, mid, S * 3.9, NSFontWeightHeavy, C(L->on, 1), 1, 0.4);
         }
         else if (badge) word(badge, o->x + o->w - 4, mid, S * 4.0, NSFontWeightSemibold, C(INK, 0.85), 2, 0.8);
      }
      strokeRound(r, rad, 1, C(CARD_EDGE, 1));
      break;
   }
   case XG_ROW: {   /* the entry in use full, in its tint; the cursor a bright ring; a place's number faint before what it holds */
      const int fl = o->a & 255, tint = o->a >> 8;
      const BOOL used = (fl & XR_USED) != 0, cursor = (fl & XR_CURSOR) != 0, empty = (fl & XR_EMPTY) != 0;
      const NSRect r = NSInsetRect(px(o->x, o->y - 1, o->w, 7), 0, 0.6);
      NSColor *tc = C(tint ? familyColor(tint - 1) : L->surface, 1), *ink = used ? C(L->on, 1) : empty ? C(FAINT, 1) : tint ? tc : C(L->ink, 1);
      const NSFontWeight wt = used ? NSFontWeightBold : NSFontWeightMedium;
      if (used) fillRound(r, 4, tc);
      if (cursor) strokeRound(NSInsetRect(r, 0.2, 0.2), 4, 1.6, C(RING, 1));
      NSString *text = str(t);
      if (fl & XR_CENTRED) word(text, o->x + o->w / 2.0, o->y, S * 4.9, wt, ink, 1, 0.5);
      else if (text.length > 5 && [[text substringWithRange:NSMakeRange(2, 3)] isEqualToString:@" - "]) {
         word([text substringToIndex:2], o->x + 2.5, o->y, S * 4.3, NSFontWeightSemibold, used ? C(L->on, 0.6) : C(FAINT, 1), 0, 0.3);
         word([[text substringFromIndex:5] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet], o->x + 12, o->y, S * 4.9, wt, ink, 0, 0.6);
      }
      else word(text, o->x + 2.5, o->y, S * 4.9, wt, ink, 0, 0.5);
      if (fl & XR_STAR) word(@"★", o->x + o->w - 2.5, o->y, S * 3.6, NSFontWeightRegular, C(used ? L->on : 0xffd76a, 1), 2, 0);
      break;
   }
   case XG_TRI: tri(px(o->x, o->y, o->w, o->h), o->a & 3, [self ink:o kind:2 flip:flip], (o->a & 4) != 0); break;
   case XG_INFINITY: say(@"∞", mono(S * 5.5, NSFontWeightBold), [self ink:o kind:2 flip:flip], pt(o->x + 4.5, o->y + 4.2), 1); break;
   case XG_ICON: [self icon:o->a & 255 in:px(o->x, o->y, o->w, o->h) color:C(flip ? L->on : (o->a & 0x100) ? L->surface : L->ink, o->a & 0x200 ? 0.22 : 1) context:g]; break;   /* 0x200: faint */
   case XG_TILE: {   /* a card: its picture in its own colour, lit where the cursor is */
      const int icon = o->a & 255;
      const BOOL picked = (o->a & XGT_PICKED) != 0, faint = (o->a & XGT_FAINT) != 0, wide = o->w > 2 * o->h;
      const unsigned tint = icon < (int)(sizeof kTileTint / sizeof *kTileTint) && kTileTint[icon] ? kTileTint[icon] : L->surface;
      const NSRect r = NSInsetRect(px(o->x, o->y, o->w, o->h), 0.8, 0.8);
      fillRound(r, 6, picked ? C(tint, 0.17) : faint ? C(tint, 0.09) : C(0x1d2733, 1));
      if (picked || faint) strokeRound(r, 6, picked ? 1.5 : 1, C(tint, picked ? 1 : 0.5));
      NSColor *ic = C(tint, picked || faint ? 1 : 0.8), *tx = picked ? C(VALUE, 1) : C(L->ink, faint ? 0.95 : 0.8);
      if (wide) {
         [self icon:icon in:px(o->x + 3, o->y + 2, (o->h - 4) * 16 / 14.0, o->h - 4) color:ic context:g];
         word(str(t), o->x + 16, o->y + o->h / 2.0 - 2.5, S * 4.7, picked ? NSFontWeightBold : NSFontWeightSemibold, tx, 0, 1.0);
      } else {
         [self icon:icon in:px(o->x + (o->w - 14.9) / 2.0, o->y + 2.6, 14.9, 13) color:ic context:g];
         word(str(t), o->x + o->w / 2.0, o->y + o->h - 6.6, S * 4.3, picked ? NSFontWeightBold : NSFontWeightSemibold, tx, 1, 1.0);
      }
      break;
   }
   case XG_GROUP: {   /* a well, its heading inside at the top; its edge lit while the cursor is in it */
      const BOOL focus = o->a & 1;
      const NSRect r = *t ? px(o->x, o->y - 4, o->w, o->h + 6) : px(o->x, o->y, o->w, o->h);
      fillRound(r, 5, C(WELL, 1));
      strokeRound(NSInsetRect(r, 0.5, 0.5), 5, focus ? 1.4 : 1, focus ? C(L->surface, 0.9) : C(WELL_EDGE, 1));
      word(str(t), o->x + 3, o->y - 2.2, S * 3.7, NSFontWeightBold, focus ? C(L->surface, 1) : C(SOFT, 1), 0, 1.1);
      break;
   }
   case XG_FIELD: {   /* its name, dots, its value; ON and OFF with a switch; the value full where the cursor is */
      NSString *all = str(t), *name = all, *val = @"";
      const NSRange tab = [all rangeOfString:@"\t"];
      if (tab.location != NSNotFound) { name = [all substringToIndex:tab.location]; val = [all substringFromIndex:tab.location + 1]; }
      if ([name hasSuffix:@":"]) name = [name substringToIndex:name.length - 1];
      const BOOL focus = (o->a & XGF_CURSOR) != 0, stacked = o->h != o->y, on = [val isEqualToString:@"ON"], sw = (o->a & XGF_SWITCH) != 0;
      const double end = o->x + word(name, o->x, o->y, S * (stacked ? 3.7 : 4.7), stacked ? NSFontWeightBold : NSFontWeightMedium, C(stacked ? SOFT : 0xb4bfcc, 1), 0, stacked ? 1.1 : 0.5);
      NSFont *vf = mono(S * 4.9, focus ? NSFontWeightBold : NSFontWeightSemibold);
      const double tx = o->w + (sw ? 8.5 : 0), vw = vf ? ([val sizeWithAttributes:@{NSFontAttributeName: vf, NSKernAttributeName: @0.5}].width - 0.5) / S : 0;
      if (!stacked) {
         [C(KEY_EDGE, 1) setFill];
         for (double dx = end + 2.5; dx < o->w - 3; dx += 2) CGContextFillEllipseInRect(g, CGRectMake(pt(dx, 0).x - 0.7, pt(0, o->y + 4.2).y - 0.7, 1.4, 1.4));
      }
      if (focus) fillRound(NSInsetRect(px(o->w - 1.8, o->h - 1, tx - o->w + vw + 3.6, 7), 0, 0.6), 4, C(L->surface, 1));
      if (sw) toggle(g, px(o->w, o->h + 0.3, 6.6, 4.4), on, focus ? C(L->on, 0.85) : on ? C(PLAYG, 1) : C(KEY_EDGE, 1), focus ? C(L->surface, 1) : on ? C(VALUE, 1) : C(SOFT, 1));
      word(val, tx, o->h, S * 4.9, focus ? NSFontWeightBold : NSFontWeightSemibold, focus ? C(L->on, 1) : sw && !on ? C(SOFT, 1) : C(VALUE, 1), 0, 0.5);
      break;
   }
   case XG_CHIP: {   /* 1: on, full; 4: a value, a key's face; else off, an outline; 2: the cursor's ring round it */
      const BOOL on = o->a & 1, cursor = (o->a & 2) != 0, val = (o->a & 4) != 0;
      const NSRect r = NSInsetRect(px(o->x, o->y - 1, o->w, 7), 0.5, 0.6);
      if (on) fillRound(r, 4, C(L->surface, 1));
      else { if (val) fillRound(r, 4, C(KEYCAP, 1)); strokeRound(NSInsetRect(r, 0.5, 0.5), 4, 1.1, C(KEY_EDGE, 1)); }
      if (cursor) strokeRound(NSInsetRect(r, -1.6, -1.6), 5.5, 1.6, C(RING, 1));
      word(str(t), o->x + o->w / 2.0, o->y, S * 4.6, on ? NSFontWeightBold : NSFontWeightSemibold, on ? C(L->on, 1) : val ? C(VALUE, 1) : C(SOFT, 1), 1, 0.4);
      break;
   }
   case XG_SCROLL: {   /* w entries, a & 255 the first shown, a >> 8 how many */
      const double n = o->w > 0 ? o->w : 1, top = o->a & 255, shown = o->a >> 8;
      fillRound(px(o->x + 0.15, o->y, 0.7, o->h), S * 0.35, C(WELL_EDGE, 1));
      fillRound(px(o->x + 0.15, o->y + o->h * top / n, 0.7, fmax(2, o->h * shown / n)), S * 0.35, C(L->surface, 0.85));
      break;
   }
   case XG_NAME: {   /* the place's number, then a box a letter; the cursor's full, with the two ways its letter turns */
      const int pre = o->w, n = (int)strlen(t);
      char num[8] = "";
      for (int i = 0, k = 0; i < pre && i < n && k < 7; ++i) if (t[i] != '-') { num[k++] = t[i]; num[k] = 0; }
      NSFont *f = mono(S * 6.6, NSFontWeightBold);
      word(str(num), o->x + 6 * pre - 3.5, o->y + 1, S * 5.6, NSFontWeightBold, C(SOFT, 1), 2, 0);
      for (int i = pre; i < n; ++i) {
         const double gx = o->x + 6 * i;
         const BOOL at = i - pre == o->a;
         const NSRect k = px(gx - 0.5, o->y - 2, 5.4, 11);
         fillRound(k, 3.5, at ? C(L->surface, 1) : C(WELL, 1));
         if (!at) strokeRound(NSInsetRect(k, 0.5, 0.5), 3.5, 1, C(WELL_EDGE, 1));
         else { tri(px(gx + 1.1, o->y - 4.6, 2.2, 1.5), 2, C(L->surface, 1), NO); tri(px(gx + 1.1, o->y + 10.1, 2.2, 1.5), 3, C(L->surface, 1), NO); }
         NSString *c = t[i] == ' ' ? nil : glyphOf((unsigned char)t[i], XF_FONT_BOLD);
         if (c && f) say(c, f, C(at ? L->on : VALUE, 1), NSMakePoint(pt(gx + 2.2, 0).x, pt(0, o->y + 3.5).y + f.capHeight / 2), 1);
      }
      break;
   }
   case XG_SLOT: {
      const BOOL used = o->a & 1, cursor = (o->a & 2) != 0;
      const NSRect r = NSInsetRect(px(o->x, o->y, o->w, o->h), 0.8, 0.8);
      fillRound(r, 5, used ? C(L->surface, 1) : C(WELL, 1));
      if (!used) strokeRound(NSInsetRect(r, 0.5, 0.5), 5, 1, C(WELL_EDGE, 1));
      if (cursor) strokeRound(NSInsetRect(r, -1.4, -1.4), 6.2, 1.6, C(RING, 1));
      word(str(t), o->x + o->w / 2.0, o->y + o->h / 2.0 - 2.5, S * 6.2, NSFontWeightBold, used ? C(L->on, 1) : C(L->ink, 1), 1, 0);
      break;
   }
   case XG_LABEL: {   /* a caption; before it the knob that sets what it names, as a key */
      double at = o->x;
      if (o->a) {
         const NSRect k = px(o->x - 0.3, o->y - 0.2, 3.8, 5.2);
         fillRound(k, 2.2, C(KEYCAP, 1));
         strokeRound(NSInsetRect(k, 0.5, 0.5), 2.2, 1, C(KEY_EDGE, 1));
         word([NSString stringWithFormat:@"%c", (char)o->a], o->x + 1.6, o->y - 0.1, S * 3.3, NSFontWeightBold, C(L->surface, 1), 1, 0);
         at += 4.7;
      }
      word(str(t), at, o->y, S * 3.7, NSFontWeightBold, C(o->h == 1 ? L->surface : SOFT, 1), o->w == 1, 1.0);
      break;
   }
   case XG_TABS: {   /* a strip under the title bar, the tabs on it */
      const NSRect r = px(o->x, o->y, o->w, o->h);
      [C(0x121820, 1) setFill];
      NSRectFill(r);
      [C(CARD_EDGE, 1) setFill];
      NSRectFill(NSMakeRect(NSMinX(r), NSMaxY(r) - 1, r.size.width, 1));
      break;
   }
   case XG_TAB: {
      const BOOL open = (o->a & 1) != 0, close = (o->a & 2) != 0;   /* close: six tabs side by side, each a little narrower and squarer so that they do not touch */
      const NSRect r = NSInsetRect(close ? px(o->x + 0.5, o->y, o->w - 1, o->h - 1) : px(o->x, o->y, o->w, o->h - 1), 0, 0.5);
      const CGFloat rad = close ? r.size.height / 4 : r.size.height / 2;
      if (open) fillRound(r, rad, C(L->surface, 1));
      else strokeRound(r, rad, 1.2, C(0x3d4957, 1));
      word(str(t), o->x + o->w / 2.0, o->y + 1, S * 4.6, open ? NSFontWeightBold : NSFontWeightSemibold, C(open ? L->on : SOFT, 1), 1, 0.5);
      break;
   }
   default: break;
   }
}
/* What lies in the rectangle so far, lit and unlit swapped: its area in the inverted colour, then everything there again
 * from the last thing that covered it, with the inks the other way. */
- (void)paintInvert:(int)i flip:(int)flip depth:(int)depth context:(CGContextRef)g {
   const XGraph *G = &_panel.g;
   const XGOp *o = &G->op[i];
   const NSRect r = px(o->x, o->y, o->w, o->h);
   if (depth > 3) return;
   int from = 0;
   for (int j = i - 1; j >= 0; --j) {
      const XGOp *q = &G->op[j];
      if ((q->op == XG_FILL || q->op == XG_WINDOW) && q->x <= o->x && q->y <= o->y && q->x + q->w >= o->x + o->w && q->y + q->h >= o->y + o->h) { from = j; break; }
   }
   CGContextSaveGState(g);
   CGContextClipToRect(g, r);
   const Look *L = &kLook[o->role < XC_COUNT ? o->role : 0];
   fillRound(r, S * 0.9, C(flip ? L->paper : L->hi, 1));
   [self paintFrom:from to:i flip:!flip depth:depth + 1 context:g];
   CGContextRestoreGState(g);
}
- (void)paintFrom:(int)from to:(int)to flip:(int)flip depth:(int)depth context:(CGContextRef)g {
   const XGraph *G = &_panel.g;
   for (int i = from; i < to && i < G->n; ++i) {
      const XGOp *o = &G->op[i];
      if (o->op == XG_INVERT) [self paintInvert:i flip:flip depth:depth context:g];
      else if (o->op == XG_MAIN) { if (!depth) [self paintMain:g]; }
      else [self paintOp:o flip:flip context:g];
   }
}

/* ---- the main screen, painted from its values ---- */

static NSString *patName(int p) { return [NSString stringWithFormat:@"%c%02d", 'A' + (p >> 4 & 7), (p & 15) + 1]; }
/* Text with its capitals' middle at y (LCD pixels), its left, middle or right end at x (align 0, 1, 2). */
static CGFloat sayAt(NSString *t, NSFont *f, NSColor *c, double x, double y, int align) {
   if (!f) { textMissed = YES; return 0; }
   const CGFloat w = [t sizeWithAttributes:@{NSFontAttributeName: f}].width;
   say(t, f, c, NSMakePoint(pt(x, 0).x, pt(0, y).y + f.capHeight / 2), align);
   return w;
}
/* the same in the middle, made smaller until it is no wider than room (pixels) */
static void sayFit(NSString *t, CGFloat size, NSFontWeight weight, NSColor *c, double x, double y, double room) {
   NSFont *f = mono(size, weight);
   for (int i = 0; f && i < 6 && [t sizeWithAttributes:@{NSFontAttributeName: f}].width > room * S; ++i) f = mono(size *= 0.9, weight);
   sayAt(t, f, c, x, y, 1);
}
/* The main screen's grid, in LCD pixels: a margin round it all, the left column, a gutter, four columns of tiles in two
 * rows. Everything on the left lines up with the tiles' rows. */
static const double kM = 1.2, kGap = 0.8, kLeftW = 45, kGridX = 47.4, kTileW = (128 - 1.2 - 47.4 - 3 * 0.8) / 4, kTileH = (64 - 2 * 1.2 - 0.8) / 2;
/* Keep the destinations in the gap between the bezel and the panel divider. */
static NSRect routeRect(int l) { return NSMakeRect(134 + 135 * l, 264, 130, 22); }
- (unsigned)routeUnderMouse {
   if (_pin >= 0) return 1u << _pin;
   for (int l = 0; l < 3; ++l)
      if (NSPointInRect(_routePoint, routeRect(l)) || NSPointInRect(_routePoint, [self pinRect:l]) ||
          NSPointInRect(_routePoint, _cap[XB_PAGE_SYN + 4 + l])) return 1u << l;
   if (_panel.g.has_main) for (int k = 0; k < 8; ++k)
      if (NSPointInRect(_routePoint, [self tileRect:k]) || NSPointInRect(_routePoint, _dial[XN_DATA_A + k]))
         return mt_lfo_sources(_routes, _panel.g.main.page + 1, k);
   return 0;
}
- (void)followRoutes {
   MtLfoRoute routes[3] = {0};
   MxMotion motion = {0};
   const BOOL show = mx_ui_lfo_routes(_p, routes, &motion);
   if (memcmp(&_motion, &motion, sizeof motion)) {
      _motion = motion;
      if (show && _panel.g.has_main && !_panel.g.main.song) [self setNeedsDisplayInRect:_bezel];
   }
   if (show != _showRoutes) [self.window invalidateCursorRectsForView:self];
   const BOOL changed = show != _showRoutes || memcmp(routes, _routes, sizeof routes);
   _showRoutes = show;
   if (changed) memcpy(_routes, routes, sizeof routes);
   const unsigned hot = show ? [self routeUnderMouse] : 0;
   if (changed || hot != _routeHot) {
      _routeHot = hot;
      [self setNeedsDisplayInRect:NSUnionRect(routeRect(0), routeRect(2))];
      [self setNeedsDisplayInRect:_bezel];
      [self setNeedsDisplayInRect:NSMakeRect(861, 30, 120, 202)];
   }
}
- (void)drawLfoRoutes {
   for (int l = 0; l < 3; ++l) {
      const MtLfoRoute *r = &_routes[l];
      const BOOL hot = (_routeHot >> l) & 1, dim = !r->depth || !r->available;
      const NSRect box = routeRect(l);
      if (hot) {
         strokeRound(NSInsetRect(_cap[XB_PAGE_SYN + 4 + l], -1, -1), 5, 1, C(kPage[4], 1));
         if (r->available && r->page >= 1 && r->page <= 7 && r->page != 5 + l)
            strokeRound(NSInsetRect(_cap[XB_PAGE_SYN + r->page - 1], -1, -1), 5, 1, C(kPage[4], 1));
      }
      if (![self wants:box]) continue;
      fillRound(box, 4, C(hot ? 0x3e2e3c : 0x24262f, 1));
      if (hot) strokeRound(NSInsetRect(box, 0.5, 0.5), 4, 1, C(kPage[4], 1));
      NSColor *accent = C(dim && !hot ? MUTED : kPage[4], 1);
      const CGFloat x = NSMinX(box), y = NSMidY(box) - 6.5;
      drawText((char[]){'1' + l, 0}, NSMakeRect(x + 6, y, 9, 14), 10.5, NSFontWeightBold, accent, NSTextAlignmentLeft);
      drawText("›", NSMakeRect(x + 16, y, 8, 14), 11, NSFontWeightSemibold, C(MUTED, 1), NSTextAlignmentLeft);
      drawText(r->name, NSMakeRect(x + 26, y, 68, 14), 10, NSFontWeightSemibold, C(dim && !hot ? MUTED : VALUE, 1), NSTextAlignmentLeft);
      char depth[8] = "–";
      if (r->available) snprintf(depth, sizeof depth, "D %d", r->depth);
      drawText(depth, NSMakeRect(x + 94, y + 0.5, 30, 14), 9.5, NSFontWeightSemibold, accent, NSTextAlignmentRight);
   }
}
- (void)paintSources:(int)k tile:(NSRect)tile {
   const XGMain *m = &_panel.g.main;
   const unsigned mask = mt_lfo_sources(_routes, m->page + 1, k);
   const BOOL hot = mt_lfo_highlight(_routes, _routeHot, m->page + 1, k);
   if (hot) strokeRound(tile, 5, 1.5, C(kPage[4], 1));
   const CGFloat d = m->song ? 8.5 : 9.5, y = NSMidY(tile) + (m->song ? 1 : 24.1);
   CGFloat cx = NSMidX(tile) - 0.5 * (d + 2) * (__builtin_popcount(mask) - 1);
   for (int l = 0; l < 3; ++l) if (mask >> l & 1) {
      fillRound(NSMakeRect(cx - d / 2, y - d / 2, d, d), d / 2, C((_routeHot >> l & 1) ? VALUE : kPage[4], 1));
      NSFont *font = mono(m->song ? 7 : 8, NSFontWeightBold);
      say([NSString stringWithFormat:@"%d", l + 1], font, C(DARK, 1), NSMakePoint(cx, y + font.capHeight / 2), 1);
      cx += d + 2;
   }
}
- (void)paintMain:(CGContextRef)g {
   const XGMain *m = &_panel.g.main;
   if (!_panel.g.has_main) return;
   NSColor *soft = C(SOFT, 1), *dim = C(0x3a4654, 1);
   const double top = kM, low = kM + kTileH + kGap, nameY = 3.8;   /* the rows' tops; where a row's small labels stand */
   /* the tempo, its capitals' top level with the labels' */
   NSFont *big = rounded(S * 8.6, NSFontWeightBold), *small = rounded(S * 4.6, NSFontWeightSemibold);
   const double tempoY = top + 2.6 + big.capHeight / S / 2;
   if (m->ext) sayAt(@"EXT", big, C(VALUE, 1), 2.4, tempoY, 0);
   else {
      const CGFloat w = sayAt([NSString stringWithFormat:@"%d", m->bpm], big, C(VALUE, 1), 2.4, tempoY, 0);
      say([NSString stringWithFormat:@".%d", m->tenth], small, soft, NSMakePoint(pt(2.4, 0).x + w + 1, pt(0, tempoY).y + big.capHeight / 2), 0);
   }
   const double bpmY = tempoY + big.capHeight / S / 2 + 2.6;
   sayAt(@"BPM", mono(S * 2.5, NSFontWeightSemibold), dim, 2.6, bpmY, 0);
   for (int i = 0; i < 4; ++i)   /* the beats of the bar, the one playing lit */
      fillRound(px(12.8 + 4.25 * i, bpmY - 1.1, 3.4, 2.2), 2.4 * S / 3, m->beat == i ? C(ACCENT, 1) : C(0x3c4a59, 1));
   /* the track in focus, recording, the transport: one row */
   const double rowY = 22.4;
   const NSRect trk = px(2.4, rowY - 3, 12, 6);
   fillRound(trk, 3 * S, C(m->poly ? 0xc4a3ff : 0x26313d, 1));
   sayAt(m->poly ? @"POLY" : [NSString stringWithFormat:@"T%d", m->track + 1], mono(S * 3, NSFontWeightBold), C(m->poly ? ON : VALUE, 1), 8.4, rowY, 1);
   if (m->rec == 2) sayAt(@"STEP", mono(S * 3, NSFontWeightBold), C(RECR, 1), 22, rowY, 1);   /* STEP RECORDING: the word, as the unit has it there */
   else {
      if (m->rec) { [C(RECR, 1) setFill]; CGContextFillEllipseInRect(g, px(15.6, rowY - 2.5, 5, 5)); }
      const NSRect sign = px(22.4, rowY - 3, 6, 6);
      if (m->run == 1) tri(NSInsetRect(sign, 0.6, 0), 0, C(PLAYG, m->lit ? 1 : 0.4), NO);
      else if (m->run == 2) { fillRound(NSMakeRect(NSMinX(sign) + 1.5, NSMinY(sign) + 1, 4.5, sign.size.height - 2), 1.5, C(INK, 1)); fillRound(NSMakeRect(NSMaxX(sign) - 6, NSMinY(sign) + 1, 4.5, sign.size.height - 2), 1.5, C(INK, 1)); }
      else fillRound(NSInsetRect(sign, 1.2, 1.2), 2.5, C(0x6b7684, 1));
   }
   [dim setFill];
   NSRectFill(NSMakeRect(pt(30.6, 0).x - 0.5, pt(0, top + 1.2).y, 1, (kTileH - 2.4) * S));
   /* the level of the track in focus */
   const double meterX = 35.6, meterW = 5.8, meterTop = top + 6.4, meterBot = top + kTileH - 1.6;
   sayAt(@"LEV", mono(S * 2.6, NSFontWeightSemibold), soft, meterX + meterW / 2, top + nameY, 1);
   const NSRect meter = px(meterX, meterTop, meterW, meterBot - meterTop);
   fillRound(meter, 4, C(0x161e26, 1));
   if (m->midi) {   /* MIDI SEQ mode: no level */
      CGContextSaveGState(g);
      CGContextClipToRect(g, meter);
      CGContextSetStrokeColorWithColor(g, C(0x3a4654, 1).CGColor);
      CGContextSetLineWidth(g, 1.2);
      for (CGFloat d = -meter.size.height; d < meter.size.width; d += 4) { CGContextMoveToPoint(g, NSMinX(meter) + d, NSMaxY(meter)); CGContextAddLineToPoint(g, NSMinX(meter) + d + meter.size.height, NSMinY(meter)); }
      CGContextStrokePath(g);
      CGContextRestoreGState(g);
   } else if (m->level) {
      const CGFloat h = meter.size.height * m->level / 127.0;
      const NSRect bar = NSMakeRect(NSMinX(meter), NSMaxY(meter) - h, meter.size.width, h);
      CGContextSaveGState(g);
      [[NSBezierPath bezierPathWithRoundedRect:bar xRadius:4 yRadius:4] addClip];
      NSGradient *grad = [[NSGradient alloc] initWithColorsAndLocations:C(PLAYG, 1), 0.0, C(0xffd60a, 1), 0.72, C(RECR, 1), 1.0, nil];
      [grad drawInRect:meter angle:-90];
      CGContextRestoreGState(g);
   }
   [C(0x2a3440, 1) setFill];
   for (int i = 0; i <= 7; ++i) {   /* ticks either side, from the meter's top to its bottom */
      const CGFloat y = pt(0, meterTop + (meterBot - meterTop) * i / 7.0).y - 0.5;
      NSRectFill(NSMakeRect(pt(meterX - 2.3, 0).x, y, S * 1.4, 1));
      NSRectFill(NSMakeRect(pt(meterX + meterW + 0.9, 0).x, y, S * 1.4, 1));
   }
   /* the kit: a card level with the lower row of tiles */
   const NSRect kit = px(kM, low, kLeftW, 13.4);
   fillRound(kit, 6, C(ACCENT, 0.13));
   strokeRound(kit, 6, 1, C(ACCENT, 0.35));
   NSFont *kf = mono(S * 2.9, NSFontWeightBold), *nf = mono(S * 3.7, NSFontWeightSemibold);
   const double kitMid = low + 6.7, lines = (kf.capHeight + nf.capHeight) / S + 3.2;   /* two lines, their block in the card's middle */
   sayAt([NSString stringWithFormat:@"KIT %02d", m->kit + 1], kf, C(ACCENT, 1), kM + kLeftW / 2, kitMid - lines / 2 + kf.capHeight / S / 2, 1);
   sayFit(str(m->kit_name), S * 3.7, NSFontWeightSemibold, C(VALUE, 1), kM + kLeftW / 2, kitMid + lines / 2 - nf.capHeight / S / 2, kLeftW - 3);
   /* the pattern playing, and the one asked for or chained */
   NSFont *pf = rounded(S * 5.6, NSFontWeightBold);
   const double patY = 51.1;
   if (m->song_row) {
      const CGFloat w = sayAt(patName(m->now), pf, C(VALUE, 1), 2.4, patY, 0);
      if (m->reps[0]) sayAt(str(m->reps), mono(S * 3, NSFontWeightSemibold), soft, 2.4 + w / S + 2, patY, 0);
   } else if (m->chain >= 0 || m->next != m->now) {
      const CGFloat w = sayAt(patName(m->now), pf, C(VALUE, 1), 2.4, patY, 0);
      if (m->chain < 0 || m->run != 1 || m->lit) {
         const double arrow = 2.4 + w / S + 3;
         sayAt(m->chain >= 0 ? @"»" : @"→", rounded(S * 4.4, NSFontWeightBold), C(ACCENT, 1), arrow, patY - 0.2, 1);
         sayAt(patName(m->chain >= 0 ? m->chain : m->next), pf, C(ACCENT, 1), arrow + 3, patY, 0);
      }
   } else {
      const double h = pf.capHeight / S;
      tri(px(2.4, patY - h / 2, h * 0.72, h), 0, C(ACCENT, 1), NO);
      sayAt(patName(m->now), pf, C(VALUE, 1), 2.4 + h * 0.72 + 1.8, patY, 0);
   }
   /* the machine, in its family's colour, on the screen's bottom line */
   const NSRect strip = px(kM, 64 - kM - 7.4, kLeftW, 7.4);
   fillRound(strip, 3.7 * S, C(m->midi ? kPage[7] : familyColor(m->machine_id), 0.92));
   char name[24];
   snprintf(name, sizeof name, "%s", m->machine);
   NSMutableString *mt = [NSMutableString new];
   for (int i = 0; name[i]; ++i) [mt appendString:(unsigned char)name[i] == 0x7f ? @" ▸ " : [NSString stringWithFormat:@"%c", name[i]]];
   sayFit(mt, S * 3.5, NSFontWeightBold, C(ON, 1), kM + kLeftW / 2, 64 - kM - 3.7, kLeftW - 4);
   /* the data page's eight knobs: tiles in the page's colour */
   const unsigned pc = kPage[m->midi && m->page >= 7 ? 7 : m->page < 8 ? m->page : 0];
   const double th = m->song ? (kTileH - kGap) / 2 : kTileH;   /* SONG MODE: both rows in the upper half */
   for (int k = 0; k < 8; ++k) {
      const XGCell *c = &_panel.g.cell[k];
      const double x0 = kGridX + (k & 3) * (kTileW + kGap), y0 = kM + (k >> 2) * (th + kGap), cx = x0 + kTileW / 2;
      const NSRect tile = px(x0, y0, kTileW, th);
      const BOOL held = c->locked == XGL_HELD, playing = c->locked == XGL_PLAYING;
      fillRound(tile, 5, C(c->kind == XGC_NONE ? TILE_OFF : held ? 0x2a2112 : TILE, 1));
      if (c->shown && !c->locked) strokeRound(tile, 5, 1, C(pc, 0.55));
      if (c->kind == XGC_NONE) continue;
      if (_showRoutes) [self paintSources:k tile:tile];
      NSColor *hue = C(c->locked ? AMBER : pc, 1);
      if (c->locked) {
         const NSRect label = px(x0 + 1.6, y0 + nameY - 2.35, kTileW - 3.2, 4.7);
         if (held) fillRound(label, 3.5, hue);
         else strokeRound(label, 3.5, 1, hue);
      }
      sayFit(str(c->name), S * 2.9, NSFontWeightBold, held ? C(ON, 1) : playing || c->shown ? hue : soft,
             cx, y0 + nameY, kTileW - (c->locked ? 4.8 : 1.5));
      if (m->song) {   /* SONG MODE: the values as numbers, or in real units */
         sayFit(str(c->precise[0] ? c->precise : c->number), S * (c->precise[0] ? 3.4 : 4.2), NSFontWeightBold, c->locked ? hue : C(VALUE, 1), cx, y0 + th - 3.7, kTileW - 1.5);
         continue;
      }
      const BOOL routed = _showRoutes && mt_lfo_assigned(_routes, m->page + 1, k);
      const BOOL host = _showRoutes && _motion.host[k] >= 0;
      const MtLfoSpan span = _motion.lfo[k];
      const double lineY = y0 + th - 4.0, midY = (y0 + nameY + lineY) / 2 - (routed ? 1.9 / S : 0);
      const NSPoint mid = pt(cx, midY);
      const double shown = c->value / 12700.0, kit = _panel.knob[XN_DATA_A + k] / 127.0;
      const CGFloat lockR = routed ? 15.6 : 6.5 * S;
      if (host) layerArc(g, mid, routed ? 19 : 23.5, shown, _motion.host[k] / 12700.0, 1.6, C(0xb18cff, 1));
      if (span.sources) layerArc(g, mid, 22.4, span.from / 12700.0, span.to / 12700.0, 1.6, C(kPage[4], 1));
      if (c->kind == XGC_LIST) {
         if (playing && (routed || host)) layerArc(g, mid, lockR, kit, shown, 1.6, hue);
         CGContextSaveGState(g);
         if (routed) {
            CGContextTranslateCTM(g, mid.x, mid.y);
            CGContextScaleCTM(g, 0.72, 0.72);
            CGContextTranslateCTM(g, -mid.x, -mid.y);
         }
         NSColor *pic = c->shown || c->locked ? hue : C(pc, 0.85);
         if (c->picture == XG_WAVE) waveShape(g, NSMakeRect(mid.x - 5.6 * S, mid.y - 3.2 * S, 11.2 * S, 6.4 * S), c->pic_arg, pic, 2);
         else if (c->picture == XG_SHEET) sheet(g, NSMakeRect(mid.x - 4.5 * S, mid.y - 4.5 * S, 9 * S, 9 * S), c->pic_arg, pic);
         else if (c->picture == XG_FRAME) {   /* MIDI's LEN and PCHG: a box with a dotted line */
            const NSRect r = NSMakeRect(mid.x - 6 * S, mid.y - 3.2 * S, 12 * S, 6.4 * S);
            strokeRound(r, 4, 1.4, pic);
            for (int i = 0; i < 5; ++i) { [pic setFill]; CGContextFillEllipseInRect(g, CGRectMake(NSMinX(r) + r.size.width * (0.2 + 0.15 * i) - 1.1, NSMidY(r) - 1.1, 2.2, 2.2)); }
         }
         else disc(g, mid, 4.6 * S, _turn[k] >= 0 ? _turn[k] : c->pic_arg & 7, c->pic_arg, pic, C(SCREEN, 1), C(VALUE, 1));
         CGContextRestoreGState(g);
         sayFit(str(c->number), S * 3, NSFontWeightBold, playing ? hue : C(VALUE, 1), cx, lineY, kTileW - 1.2);
         continue;
      }
      /* The LCD shows both positions. The panel's DATA ENTRY knobs always point to the kit. */
      /* FILT's lavender and the LFO pages' pink can read as a second
       * modulation. Use white for the inner scale when those inks meet. */
      const BOOL neutral = (host && pc == kPage[2]) || (routed && pc == kPage[4]) || (playing && pc == kPage[1] && (host || routed));
      gauge(g, mid, routed ? 12.2 : 5 * S, playing ? kit : shown, c->bipolar, C(TRACK, 1), held ? hue : C(neutral ? VALUE : pc, 1), C(VALUE, 1), routed ? 1.9 : 2.4);
      if (playing) layerArc(g, mid, lockR, kit, shown, routed ? 1.6 : 2.25, hue);
      else if (held) ringDot(g, mid, lockR, kit, 1.65, C(VALUE, 0.6));
      sayFit(str(c->number), S * 3.2, NSFontWeightBold, playing ? hue : C(VALUE, 1), cx, midY, routed ? 6.5 : 7.4);
      if (c->precise[0]) sayFit(str(c->precise), S * 2.8, NSFontWeightMedium, C(INK, 0.86), cx, lineY, kTileW - 1.2);
   }
}

- (void)drawLcd:(CGContextRef)g {
   fillRound(_bezel, 10, C(0x07090c, 1));
   strokeRound(_bezel, 10, 1, C(LINE, 1));
   S = _lcd.size.width / XLCD_W;
   O = _lcd.origin;
   NSBezierPath *screen = [NSBezierPath bezierPathWithRoundedRect:_lcd xRadius:7 yRadius:7];
   CGContextSaveGState(g);
   [screen addClip];
   [C(SCREEN, 1) setFill];
   NSRectFill(_lcd);
   [self paintFrom:0 to:_panel.g.n flip:0 depth:0 context:g];
   NSGradient *glass = [[NSGradient alloc] initWithColorsAndLocations:C(0xffffff, 0.045), 0.0, C(0xffffff, 0.0), 0.45, nil];
   [glass drawInRect:_lcd angle:90];
   CGContextRestoreGState(g);
   strokeRound(_lcd, 7, 1, C(0xffffff, 0.06));
}
- (void)drawKnob:(int)n context:(CGContextRef)g {
   const NSRect d = _dial[n];
   const CGPoint o = CGPointMake(NSMidX(d), NSMidY(d));
   const int v = _panel.knob[n];
   arc(g, o, 20, 0, 1, 2, C(LINE, 1));
   const BOOL data = n >= XN_DATA_A && n <= XN_DATA_H && _panel.g.has_main;   /* in the colour of the page they edit, as the screen's tiles */
   if (v >= 0) arc(g, o, 20, 0, v / 127.0, 2, C(data ? kPage[_panel.g.main.page < 8 ? _panel.g.main.page : 0] : ACCENT, data ? 0.9 : 0.8));
   fillRound(NSMakeRect(o.x - 16, o.y - 16, 32, 32), 16, C(KNOB, 1));
   strokeRound(NSMakeRect(o.x - 16, o.y - 16, 32, 32), 16, 1, C(CAP_EDGE, 1));
   if (v < 0) return;
   const double a = knobAngle(v / 127.0);
   CGContextSetStrokeColorWithColor(g, C(VALUE, 1).CGColor);
   CGContextSetLineWidth(g, 2);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextBeginPath(g);
   CGContextMoveToPoint(g, o.x + 5 * cos(a), o.y + 5 * sin(a));
   CGContextAddLineToPoint(g, o.x + 14 * cos(a), o.y + 14 * sin(a));
   CGContextStrokePath(g);
}
- (void)drawLed:(int)l context:(CGContextRef)g {
   const NSRect r = _led[l];
   const int v = _panel.led[l];
   const BOOL two = l <= XL_TRACK6 || (l >= XL_TRIG1 && l <= XL_TRIG16);
   unsigned color = LED_OFF;
   if (v) color = two ? (v == 1 ? LED_GREEN : v == 2 ? LED_RED : LED_YELLOW) : LED_RED;
   const BOOL round = r.size.width == r.size.height;
   const CGFloat rad = round ? r.size.width / 2 : 3;
   if (l >= XL_TRIG1 && l <= XL_TRIG16 && l - XL_TRIG1 == _panel.play) {   /* the playhead while recording: white, ringed in the trig's colour */
      CGContextSetFillColorWithColor(g, C(LED_PLAY, 0.3).CGColor);
      CGContextFillEllipseInRect(g, NSInsetRect(r, -4, -4));
      fillRound(r, rad, C(LED_PLAY, 1));
      strokeRound(r, rad, 1.6, C(v ? color : LED_PLAY, 1));
      return;
   }
   if (l >= XL_TRIG1 && l <= XL_TRIG16 && l - XL_TRIG1 == _panel.play_far) color = LED_FAR;   /* the playhead in a bar the keys do not show: blue, not a trig's red */
   if (v) {   /* a glow */
      CGContextSetFillColorWithColor(g, C(color, 0.25).CGColor);
      CGContextFillEllipseInRect(g, NSInsetRect(r, -3, -3));
   }
   fillRound(r, rad, C(color, 1));
   strokeRound(r, rad, 1, v ? C(color, 1) : C(CAP_EDGE, 0.8));
   if (l >= XL_PAGE_SYN + 4 && l <= XL_PAGE_LFO3)   /* an LFO's LED is its pin's socket: a ring says so */
      strokeRound(NSInsetRect(r, -3, -3), rad + 3, 1, _pin == l - XL_PAGE_SYN - 4 ? C(kPage[4], 1) : C(MUTED, 0.55));
}
- (void)drawCap:(int)b {
   const NSRect r = _cap[b];
   const BOOL down = xk_down(&_xk, b) != 0;
   if (b >= XB_TRIG1 && b <= XB_TRIG16) { [self drawPad:b - XB_TRIG1 down:down]; return; }
   fillRound(NSOffsetRect(r, 0, 2), 5, C(DARK, 0.8));   /* its edge */
   fillRound(r, 5, C(down ? CAP_DOWN : CAP, 1));
   strokeRound(r, 5, 1, C(down ? ACCENT : CAP_EDGE, 1));
   if (!down) { [C(VALUE, 0.08) setFill]; NSRectFill(NSMakeRect(r.origin.x + 4, r.origin.y + 2, r.size.width - 8, 1)); }
   NSColor *face = C(down ? DARK : TEXT, 1);
   const BOOL page = b >= XB_PAGE_SYN;
   if (page) drawText(kPageName[b - XB_PAGE_SYN], NSMakeRect(r.origin.x + 6, r.origin.y + 3, r.size.width - 12, 13), 9, NSFontWeightMedium, face, NSTextAlignmentLeft);
   const int dir = b == XB_UP ? 1 : b == XB_DOWN ? 2 : b == XB_LEFT || b == XB_PAGE_PREV ? 3 : b == XB_RIGHT || b == XB_PAGE_NEXT ? 4 : 0;
   if (dir) {   /* an arrow on the cap */
      const CGFloat cx = r.origin.x + 14, cy = NSMidY(r), s = 5;
      NSBezierPath *p = [NSBezierPath bezierPath];
      if (dir == 1) { [p moveToPoint:NSMakePoint(cx, cy - s)]; [p lineToPoint:NSMakePoint(cx - s, cy + s * 0.7)]; [p lineToPoint:NSMakePoint(cx + s, cy + s * 0.7)]; }
      if (dir == 2) { [p moveToPoint:NSMakePoint(cx, cy + s)]; [p lineToPoint:NSMakePoint(cx - s, cy - s * 0.7)]; [p lineToPoint:NSMakePoint(cx + s, cy - s * 0.7)]; }
      if (dir == 3) { [p moveToPoint:NSMakePoint(cx - s, cy)]; [p lineToPoint:NSMakePoint(cx + s * 0.7, cy - s)]; [p lineToPoint:NSMakePoint(cx + s * 0.7, cy + s)]; }
      if (dir == 4) { [p moveToPoint:NSMakePoint(cx + s, cy)]; [p lineToPoint:NSMakePoint(cx - s * 0.7, cy - s)]; [p lineToPoint:NSMakePoint(cx - s * 0.7, cy + s)]; }
      [p closePath];
      [face setFill];
      [p fill];
   }
   const char *k = b == XB_UP ? "↑" : b == XB_DOWN ? "↓" : b == XB_LEFT ? "←" : b == XB_RIGHT ? "→" : xk_label(b);   /* the computer key: in the middle of a TRIG key, else in the corner */
   if (b > XB_PAGE_SYN + 3) {   /* an LFO's key: its graph at the right, the computer key under the name */
      drawText(k, NSMakeRect(r.origin.x + 6, NSMaxY(r) - 15, 20, 13), 10.5, NSFontWeightMedium, C(down ? DARK : MUTED, 0.95), NSTextAlignmentLeft);
      [self drawLfo:b - XB_PAGE_SYN - 4 in:[self lfoRect:b - XB_PAGE_SYN - 4] on:_panel.led[XL_PAGE_SYN + b - XB_PAGE_SYN] != 0 face:down ? CAP_DOWN : CAP];
      return;
   }
   drawText(k, NSMakeRect(r.origin.x + 3, NSMaxY(r) - 14, r.size.width - 7, 13), 10.5, NSFontWeightMedium, C(down ? DARK : MUTED, 0.95), NSTextAlignmentRight);
}

/* ---- the LFOs' graphs on their keys, as Mono Track's LFO tabs have them ----------------------------------------------------- */

enum : unsigned { LFO_FAST = 0xff5fa2 };   /* an LFO too quick for its graph's dot to follow */
/* An LFO wave at x (0..1 of its cycle), in units of full scale: mt_wave's shapes. EXP falls by e^-4 a cycle at any speed;
 * RND is eight held steps at half scale. */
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
- (NSRect)lfoRect:(int)l { const NSRect r = _cap[XB_PAGE_SYN + 4 + l]; return NSMakeRect(NSMaxX(r) - 52, r.origin.y + 6, 46, r.size.height - 12); }
- (NSArray *)lfoRects { return @[[NSValue valueWithRect:[self lfoRect:0]], [NSValue valueWithRect:[self lfoRect:1]], [NSValue valueWithRect:[self lfoRect:2]]]; }
/* An LFO's speed in cycles a second. From 4 to 12 its graph turns from a dot on the wave to the wave in pink: at 60 frames
 * a second a faster dot lands anywhere from one frame to the next and only flickers. */
- (double)lfoHz:(int)l { return _panel.lfo[l].inc / 8388608.0 * 44100 / 384; }
- (double)lfoTrail:(int)l { return fmax(0, 1 - (_tickNow - _lfoMoved[l]) / 0.3); }   /* the dot's plume: full while it moves, gone 0.3 s after it stops */
/* Once a tick: each graph's speed eases toward its LFO's, the dot's last move is noted, RND's steps are read while they can
 * be followed, and a key whose graph would be drawn otherwise is drawn again. */
- (void)followLfos {
   const double dt = fmin(fmax(_tickNow - _lfoTick, 0), 0.1);
   _lfoTick = _tickNow;
   for (int l = 0; l < 3; ++l) {
      const XLfo *o = &_panel.lfo[l];
      const double target = fmin(fmax(([self lfoHz:l] - 4) / 8, 0), 1);
      _lfoFast[l] += (target - _lfoFast[l]) * (1 - exp(-dt / 0.08));
      if (fabs(target - _lfoFast[l]) < 0.02) _lfoFast[l] = target;
      if (o->pos != _lfoSeen[l]) { _lfoSeen[l] = o->pos; _lfoMoved[l] = _tickNow; }
      if (_lfoFast[l] < 0.5) memcpy(_lfoRnd[l], o->rnd, sizeof _lfoRnd[l]);
      uint64_t h = 0xcbf29ce484222325ULL;
      const BOOL hold = o->mode == 2;
      const long long part[] = {o->wave, o->depth == 0, (long long)floor(_lfoFast[l] * 32), hold,
                                _lfoFast[l] < 1 ? (long long)floor(o->pos / 8388608.0 * 104) : 0, _lfoFast[l] < 1 && !hold ? (long long)floor([self lfoTrail:l] * 16) : 0,
                                hold ? (long long)floor(o->hold_pos / 8388608.0 * 104) : 0, hold ? o->hold >> 16 : 0};
      for (size_t i = 0; i < sizeof part / sizeof *part; ++i) h = (h ^ (uint64_t)part[i]) * 0x100000001b3ULL;
      if (o->wave == 10) for (int k = 0; k < 8; ++k) h = (h ^ (uint8_t)_lfoRnd[l][k]) * 0x100000001b3ULL;
      if (h != _lfoSig[l]) { _lfoSig[l] = h; [self setNeedsDisplayInRect:NSInsetRect([self lfoRect:l], -4, -4)]; }
   }
}
/* The wave over one cycle, drawn from its shape so that it stays clean at any speed, on a zero line, with a dot where the
 * LFO is now trailing a plume. Fast, the dot and plume fade out while the wave turns pink and glows. In HOLD the dot stays
 * where the trig sampled the LFO, and a faint ring runs on where the next trig would sample it. face: the key's colour. */
- (void)drawLfo:(int)l in:(NSRect)g on:(BOOL)on face:(unsigned)face {
   CGContextRef ctx = NSGraphicsContext.currentContext.CGContext;
   const XLfo *o = &_panel.lfo[l];
   const int wave = o->wave;
   const double fast = _lfoFast[l], x0 = g.origin.x, w = g.size.width, mid = NSMidY(g), half = g.size.height / 2 - 1.5;
   const int8_t *rnd = _lfoRnd[l];
   CGPoint (^at)(double) = ^(double x) { return CGPointMake(x0 + x * w, mid - lfoShape(wave, x, rnd) * half); };
   const double alpha = o->depth == 0 ? 0.4 : 1;   /* DPTH 0: it moves nothing */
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
      CGContextSetStrokeColorWithColor(ctx, C(LFO_FAST, 0.3 * fast).CGColor);
      CGContextStrokePath(ctx);
   }
   CGContextAddPath(ctx, path);
   CGContextSetLineWidth(ctx, 1.5);
   CGContextSetStrokeColorWithColor(ctx, [C(on ? VALUE : TEXT, on ? 1 : 0.75) blendedColorWithFraction:fast ofColor:C(LFO_FAST, 1)].CGColor);
   CGContextStrokePath(ctx);
   CGPathRelease(path);
   const BOOL hold = o->mode == 2;
   const double x = fmin(o->pos / 8388608.0, 0.9999);
   const CGPoint p = at(x);
   if (fast < 1 && hold) {   /* where it runs on unheard */
      CGContextSetAlpha(ctx, alpha * (1 - fast));
      CGContextSetLineWidth(ctx, 1);
      CGContextSetStrokeColorWithColor(ctx, C(MUTED, 1).CGColor);
      CGContextStrokeEllipseInRect(ctx, CGRectMake(p.x - 2.5, p.y - 2.5, 5, 5));
   }
   if (hold && o->hold_pos >= 0) {   /* what its last trig sampled; before the first it sends 0 */
      const CGPoint q = CGPointMake(x0 + fmin(o->hold_pos / 8388608.0, 0.9999) * w, mid - o->hold / 8388608.0 * half);
      CGContextSetAlpha(ctx, alpha);
      CGContextSetFillColorWithColor(ctx, C(face, 1).CGColor);
      CGContextFillEllipseInRect(ctx, CGRectMake(q.x - 3.75, q.y - 3.75, 7.5, 7.5));
      CGContextSetFillColorWithColor(ctx, C(VALUE, 1).CGColor);
      CGContextFillEllipseInRect(ctx, CGRectMake(q.x - 2.5, q.y - 2.5, 5, 5));
   }
   if (fast < 1 && !hold) {
      const double trail = [self lfoTrail:l], tail = fmin(fmax(0.1 + [self lfoHz:l] * 0.12, 0.1), 0.45);
      CGContextSetAlpha(ctx, alpha * (1 - fast));
      CGContextSetFillColorWithColor(ctx, C(face, 1).CGColor);   /* a ring of the key's own colour sets the dot off the wave */
      CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 3.75, p.y - 3.75, 7.5, 7.5));
      if (trail > 0) {   /* the plume: strokes from ever nearer the dot, ever wider, adding up to a fading, widening tail */
         enum { K = 12, T = 36 };
         CGPoint q[T + 1];
         double qx[T + 1];
         for (int j = 0; j <= T; ++j) {
            qx[j] = x - tail * (1 - (double)j / T);
            if (qx[j] < 0) qx[j] += 1;
            q[j] = at(qx[j]);
         }
         for (int i = 0; i < K; ++i) {
            CGContextBeginPath(ctx);
            for (int j = i * T / K; j <= T; ++j)
               if (j == i * T / K || qx[j] < qx[j - 1]) CGContextMoveToPoint(ctx, q[j].x, q[j].y);   /* the cycle wraps */
               else CGContextAddLineToPoint(ctx, q[j].x, q[j].y);
            CGContextSetLineWidth(ctx, 1 + 3.5 * i / K);
            CGContextSetStrokeColorWithColor(ctx, C(ACCENT, 0.16 * trail).CGColor);
            CGContextStrokePath(ctx);
         }
      }
      CGContextSetFillColorWithColor(ctx, C(VALUE, 1).CGColor);
      CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 2.5, p.y - 2.5, 5, 5));
   }
   CGContextRestoreGState(ctx);
}

/* ---- the tracks' meters ------------------------------------------------------------------------------------------------ */

static const double kFull = 8388607 / 8388608.0;   /* a track's output is limited to the 24-bit word: a sample there has clipped */
static double meterPos(double lin) {   /* where a level stands on a meter, 0 bottom to 1 top: -60 dB to 0, wider at the top */
   if (lin <= 0.001) return 0;
   const double db = 20 * log10(lin);
   return db >= 0 ? 1 : pow((db + 60) / 60, 1.5);
}
static CGGradientRef meterGradient(void) {   /* green, yellow from -6 dB, orange at the top */
   static CGGradientRef made;
   if (made) return made;
   static const unsigned rgb[4] = {0x2fb855, 0x45d35e, 0xe2dc45, 0xff9f2e};
   CGFloat comp[16], at[4] = {0, meterPos(pow(10, -18 / 20.0)), meterPos(pow(10, -6 / 20.0)), 1};
   for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) comp[4 * i + k] = (rgb[i] >> (16 - 8 * k) & 255) / 255.0;
   for (int i = 0; i < 4; ++i) comp[4 * i + 3] = 1;
   CGColorSpaceRef s = CGColorSpaceCreateDeviceRGB();
   made = CGGradientCreateWithColorComponents(s, comp, at, 4);
   CGColorSpaceRelease(s);
   return made;
}
/* As a DAW's track meter: the peak (faint) jumps up and falls 24 dB a second, the RMS (solid) is the power over about 100 ms (its time constant 0.05 s,
 * 0.15 until 0.8.1: the user asked for transients to show),
 * and a sample at full scale lights the clip lamp on top until the meter is clicked. */
- (void)meters:(double)now {
   const double dt = _mAt > 0 ? fmax(0, fmin(now - _mAt, 0.5)) : 0;
   _mAt = now;
   if (_panel.heard) _mHeardAt = now;
   const BOOL update = _panel.heard || now - _mHeardAt > 0.3;   /* a new measure, or none for long: the host stopped processing, so silence */
   const double fall = pow(10, -24 * dt / 20), k = 1 - exp(-fmax(0, fmin(now - _mPowAt, 0.5)) / 0.05);
   if (update) _mPowAt = now;
   for (int t = 0; t < 6; ++t) {
      BOOL redraw = NO;
      for (int c = 0; c < 2; ++c) {
         const double p = _panel.peak[t][c], r = _panel.rms[t][c];
         _mPeak[t][c] = fmax(p, _mPeak[t][c] * fall);
         if (update) _mPow[t][c] += (r * r - _mPow[t][c]) * k;
         if (p >= kFull) _mClip[t][c] = YES;
         const int drawn[3] = {(int)lrint(48 * meterPos(_mPeak[t][c])), (int)lrint(48 * meterPos(sqrt(_mPow[t][c]))), _mClip[t][c]};
         if (memcmp(drawn, _mDrawn[t][c], sizeof drawn)) { memcpy(_mDrawn[t][c], drawn, sizeof drawn); redraw = YES; }
      }
      if (redraw) [self setNeedsDisplayInRect:NSInsetRect(_meter[t], -1, -1)];
   }
}
- (void)drawMeter:(int)t context:(CGContextRef)g {
   const NSRect r = _meter[t];
   fillRound(r, 3, C(DARK, 1));
   strokeRound(r, 3, 1, C(CAP_EDGE, 0.8));
   const CGFloat bw = (r.size.width - 6) / 2, top = r.origin.y + 7, h = r.size.height - 9, bottom = top + h;
   for (int c = 0; c < 2; ++c) {
      const CGFloat x = r.origin.x + 2 + c * (bw + 2);
      fillRound(NSMakeRect(x, r.origin.y + 2, bw, 4), 1, C(_mClip[t][c] ? LED_RED : LED_OFF, 1));   /* the clip lamp */
      fillRound(NSMakeRect(x, top, bw, h), 1, C(0x1f2228, 1));   /* the trough */
      const CGFloat pk = h * meterPos(_mPeak[t][c]), rm = fmin(pk, h * meterPos(sqrt(_mPow[t][c])));
      for (int k = 0; k < 2; ++k) {   /* the peak, then the RMS over it */
         const CGFloat l = k ? rm : pk;
         if (l < 0.25) continue;
         CGContextSaveGState(g);
         CGContextClipToRect(g, NSMakeRect(x, bottom - l, bw, l));
         CGContextSetAlpha(g, k ? 1 : 0.42);
         CGContextDrawLinearGradient(g, meterGradient(), CGPointMake(x, bottom), CGPointMake(x, top), 0);
         CGContextRestoreGState(g);
      }
   }
}

/* ---- the tracks' inputs and outputs ------------------------------------------------------------------------------------ */

/* As the user sketched them: "→" what an effect hears, "←" the buses the track goes to. The three buses are always written,
 * each in its place, the ones the track is on bright and the others faint, as EDIT KIT's three keys. A machine with no input
 * has the one line, beside its name. 6xMONO: the track's own output instead, as the buses are not heard then. GND GND faint,
 * as it has no sound. MIDI SEQ mode: the MIDI track's channel, in the MIDI page's colour. Not a button: EDIT KIT sets it. */
static const CGFloat kRouteSize = 9;   /* the legends' */
- (void)drawRoute:(int)t {
   const XRoute *r = &_panel.route[t];
   NSFont *f = mono(kRouteSize, NSFontWeightMedium), *bf = mono(kRouteSize, NSFontWeightBold), *af = mono(kRouteSize + 2, NSFontWeightBold);   /* the arrows larger: the font draws them small */
   if (!f || !bf || !af) { textMissed = YES; return; }
   const CGFloat adv = [@"0" sizeWithAttributes:@{NSFontAttributeName: f}].width, wide = 9.5 + adv * (r->channel >= 0 ? 5 : 8),   /* an arrow and "AB CD EF", or "CH 10"; 6xMONO's "OUT A" starts where the buses do, for the input's line over it */
                 x = NSMidX(_route[t]) - wide / 2, at = x + 9.5;   /* that line in the middle, in every row alike: the arrows stand in a column, an input's line starts with it */
   const BOOL two = r->in[0] && r->channel < 0;
   const CGFloat mid = NSMidY(_route[t]) - 0.5 + f.capHeight / 2, up = mid - 6, down = two ? mid + 6 : mid;   /* baselines: one line on the name's, two round it */
   const double a = r->silent ? 0.4 : 1;
   if (r->channel >= 0) {
      say(@"←", af, C(ACCENT, a), NSMakePoint(x, down + 0.5), 0);
      say([NSString stringWithFormat:@"CH %d", r->channel + 1], f, C(kPage[7], a), NSMakePoint(at, down), 0);
      return;
   }
   if (two) {
      say(@"→", af, C(ACCENT, a), NSMakePoint(x, up + 0.5), 0);
      say(@(r->in), f, C(TEXT, a), NSMakePoint(at, up), 0);
      if (r->from >= 0) say([NSString stringWithFormat:@"T%d", r->from + 1], f, C(MUTED, a), NSMakePoint(at + adv * (strlen(r->in) + 0.6), up), 0);
   }
   say(@"←", af, C(ACCENT, a), NSMakePoint(x, down + 0.5), 0);
   if (r->mono >= 0) say([NSString stringWithFormat:@"OUT %c", 'A' + r->mono], f, C(TEXT, a), NSMakePoint(at, down), 0);
   else for (int b = 0; b < 3; ++b) {
      const BOOL on = (r->out >> b & 1) != 0;
      say(@[@"AB", @"CD", @"EF"][b], on ? bf : f, C(on ? VALUE : MUTED, on ? a : fmax(0.25, 0.42 * a)), NSMakePoint(at + 3 * b * adv, down), 0);
   }
}

/* ---- the TRIG keys: what each stands for (mx_pads) ---------------------------------------------------------------------- */

/* A key and, for a TRIG key, what is written round it. */
- (NSRect)areaOf:(int)b {
   const NSRect r = _cap[b];
   return b >= XB_TRIG1 && b <= XB_TRIG16 ? NSMakeRect(NSMidX(r) - 36, r.origin.y - 8, 72, r.size.height + 30) : r;
}
/* What a change to a key asks to be drawn again. A TRIG key goes with its LED, as one rectangle (0.19.1): asked for apart in
 * one frame, as they were when a step began to play, macOS 27 drew three old pieces of the key's lock ring back over the new
 * picture, so a step with no locks showed another page's (the user's video; lab/extra/redraw). */
- (NSRect)redrawOf:(int)b {
   if (b < XB_TRIG1 || b > XB_TRIG16) return NSInsetRect(_cap[b], -3, -4);
   return NSUnionRect(NSInsetRect(_led[XL_TRIG1 + b - XB_TRIG1], -5, -5), NSInsetRect([self areaOf:b], -2, -2));
}
static CGFloat clockRad(double deg) { return (CGFloat)((deg - 90) * M_PI / 180); }   /* degrees clockwise from twelve o'clock, in the flipped view */
static void ringArc(CGContextRef g, NSPoint o, CGFloat r, const double at[2], NSColor *c) {
   CGContextSetStrokeColorWithColor(g, c.CGColor);
   CGContextSetLineWidth(g, 4.5);
   CGContextSetLineCap(g, kCGLineCapButt);
   CGContextBeginPath(g);
   CGContextAddArc(g, o.x, o.y, r, clockRad(at[0]), clockRad(at[1]), 0);
   CGContextStrokePath(g);
}
/* The ring round a TRIG key, in degrees: at the top the step's locks, a piece a data page (SYN AMP FILT EFX, then apart the
 * three LFOs); at the bottom its trigs, AMP FILT LFO read left to right. */
static const double kLockArc[7][2] = {{-107, -81}, {-77, -51}, {-47, -21}, {-17, 9}, {21, 47}, {51, 77}, {81, 107}};
static const double kTrigArc[3][2] = {{196, 220}, {168, 192}, {140, 164}};
/* A TRIG key is round, as Mono Super's pads (the user's, 0.9.1), and shows what it stands for. A step: round it its trigs at
 * the bottom (red each of AMP, FILT, LFO it has; all yellow a NOTE OFF, all green a trigless step) and its locks at the top, a
 * piece of the ring a data page in that page's colour on the screen (the three LFOs pink, apart from the others); in it its
 * notes; beside it ↗ slide and ~ swing; rimmed white while it plays; under it its number. In the other windows the rhythm
 * step's offset, the track and its machine, the pattern, the length. Dim: past the end, muted, empty or out of reach; rimmed
 * in blue the one in use, dashed the one about to change. */
- (void)drawPad:(int)i down:(BOOL)down {
   CGContextRef g = NSGraphicsContext.currentContext.CGContext;
   const XPad *d = &_panel.pad[i];
   const NSRect r = _cap[XB_TRIG1 + i];
   const NSPoint o = NSMakePoint(NSMidX(r), NSMidY(r));
   const CGFloat ring = r.size.width / 2 + 4.5;
   const double a = d->flags & XTF_DIM ? 0.35 : 1;
   CGContextSetFillColorWithColor(g, C(DARK, 0.8).CGColor);   /* its edge, then the key */
   CGContextFillEllipseInRect(g, NSOffsetRect(r, 0, 2));
   CGContextSetFillColorWithColor(g, C(down ? CAP_DOWN : CAP, 1).CGColor);
   CGContextFillEllipseInRect(g, r);
   const BOOL marked = (d->flags & (XTF_PLAY | XTF_LIT | XTF_WAIT)) != 0;
   NSBezierPath *rim = [NSBezierPath bezierPathWithOvalInRect:NSInsetRect(r, marked ? 1 : 0.5, marked ? 1 : 0.5)];
   rim.lineWidth = marked ? 2 : 1;
   if (!(d->flags & (XTF_PLAY | XTF_LIT)) && (d->flags & XTF_WAIT)) { const CGFloat dash[2] = {3, 2.5}; [rim setLineDash:dash count:2 phase:0]; }
   [C(d->flags & XTF_PLAY ? LED_PLAY : marked || down ? ACCENT : CAP_EDGE, 1) setStroke];
   [rim stroke];
   const BOOL text = d->text[0] != 0, faint = d->kind == XT_ARP && !strcmp(d->text, "REST");
   drawText(xk_label(XB_TRIG1 + i), NSMakeRect(r.origin.x, o.y - 9.5 - (text ? 4 : 0), r.size.width, 19), 14, NSFontWeightSemibold, C(down ? DARK : TEXT, down ? 0.8 : 0.62), NSTextAlignmentCenter);
   if (text) drawText(d->text, NSMakeRect(r.origin.x - 4, o.y + 4, r.size.width + 8, 11), 7.5, NSFontWeightMedium, C(down ? DARK : VALUE, (faint ? 0.45 : 0.9) * a), NSTextAlignmentCenter);
   drawText(d->label, NSMakeRect(o.x - 26, o.y + ring + 5, 52, 12), 9, NSFontWeightMedium, C(d->flags & XTF_LIT ? ACCENT : TEXT, 0.9 * a), NSTextAlignmentCenter);
   if (d->kind != XT_STEP) return;
   if (d->trigs)
      for (int t = 0; t < 3; ++t) {
         const unsigned c = d->trigs & 8 ? LED_YELLOW : !(d->trigs & 7) ? LED_GREEN : d->trigs >> t & 1 ? LED_RED : LINE;
         ringArc(g, o, ring, kTrigArc[t], C(c, a));
      }
   if (d->locks) for (int p = 0; p < 7; ++p) ringArc(g, o, ring, kLockArc[p], C(d->locks >> p & 1 ? kPage[p] : LINE, a));
   if (d->flags & XTF_SLIDE) drawText("↗", NSMakeRect(o.x + 26, o.y - 14, 10, 12), 10, NSFontWeightSemibold, C(ACCENT, a), NSTextAlignmentCenter);
   if (d->flags & XTF_SWING) drawText("~", NSMakeRect(o.x + 26, o.y + 2, 10, 12), 10, NSFontWeightSemibold, C(0xc4a3ff, a), NSTextAlignmentCenter);
}

/* ---- the refresh ------------------------------------------------------------------------------------------------------- */

- (void)tick:(id)sender { (void)sender; [self tickAt:CACurrentMediaTime()]; }
- (void)tickAt:(double)now {   /* a test's own clock */
   _tickNow = now;
   if (_scrollHeld && now > _scrollUntil) [self scrollRests];
   if (_resizedAt && now > _resizedAt + kResizePause) [self sizeSettled];
   if (_redrawAt && now > _redrawAt) { _redrawAt = 0; self.needsDisplay = YES; }
   if ([self focused] != _focus) { _focus = !_focus; self.needsDisplay = YES; }   /* its frame */
   mx_ui_panel(_p, now, &_panel);
   [self checkHolds];
   if (_pin >= 0) {
      const int was = _pinOver;
      if (mx_ui_pin(_p) != _pin) [self letGoPin];   /* a state was loaded under it */
      else { [self aimPin]; if (_pinOver != was) self.needsDisplay = YES; }
   }
   [self followRoutes];
   if (!_havePrev) {
      _havePrev = YES;
      self.needsDisplay = YES;
   } else {
      /* Host automation can move the kit dot while the displayed lock stays the same. */
      if (memcmp(_panel.lcd, _prev.lcd, sizeof _panel.lcd) || memcmp(&_panel.g, &_prev.g, sizeof _panel.g) ||
          memcmp(&_panel.knob[XN_DATA_A], &_prev.knob[XN_DATA_A], 8 * sizeof _panel.knob[0])) [self setNeedsDisplayInRect:_bezel];
      for (int l = 0; l < XL_COUNT; ++l)
         if (_panel.led[l] != _prev.led[l]) [self setNeedsDisplayInRect:l >= XL_TRIG1 && l <= XL_TRIG16 ? [self redrawOf:XB_TRIG1 + l - XL_TRIG1] : NSInsetRect(_led[l], -4, -4)];
      if (_panel.play != _prev.play || _panel.play_far != _prev.play_far)
         for (int i = 0; i < 4; ++i) { const int at = (int[]){_panel.play, _prev.play, _panel.play_far, _prev.play_far}[i]; if (at >= 0 && at < 16) [self setNeedsDisplayInRect:[self redrawOf:XB_TRIG1 + at]]; }
      for (int i = 0; i < 16; ++i)
         if (memcmp(&_panel.pad[i], &_prev.pad[i], sizeof _panel.pad[i])) [self setNeedsDisplayInRect:[self redrawOf:XB_TRIG1 + i]];
      for (int t = 0; t < 6; ++t)
         if (memcmp(&_panel.route[t], &_prev.route[t], sizeof _panel.route[t])) [self setNeedsDisplayInRect:_route[t]];
      [self followLfos];
      for (int n = 0; n <= XN_COUNT; ++n)
         if (_panel.knob[n] != _prev.knob[n] || (n >= XN_DATA_A && n <= XN_DATA_H && _panel.g.main.page != _prev.g.main.page)) [self setNeedsDisplayInRect:_dial[n]];
   }
   _prev = _panel;
   [self meters:now];
   [self turnDiscs];
   for (int b = 0; b < XB_COUNT; ++b) {
      const uint8_t d = (uint8_t)(xk_down(&_xk, b) != 0);
      if (d != _shown[b]) { _shown[b] = d; [self setNeedsDisplayInRect:[self redrawOf:b]]; }
   }
}
/* A list knob's disc turns to its new place over a few frames, the way the unit's picture steps round, rather than jumping;
 * another knob in its cell (a page or machine changed) is simply there. */
- (void)turnDiscs {
   BOOL moving = NO;
   for (int k = 0; k < 8; ++k) {
      const XGCell *c = &_panel.g.cell[k];
      if (c->kind != XGC_LIST || c->picture != XG_BALL) { _turn[k] = -1; continue; }
      const double to = c->pic_arg & 7;
      if (_turn[k] < 0 || strcmp(_turnOf[k], c->name)) { _turn[k] = to; snprintf(_turnOf[k], sizeof _turnOf[k], "%s", c->name); continue; }
      if (fabs(to - _turn[k]) < 0.02) { if (_turn[k] != to) { _turn[k] = to; moving = YES; } continue; }
      _turn[k] += (to - _turn[k]) * 0.42;   /* there in seven ticks (0.28 before 0.20.1: twelve; the user's) */
      moving = YES;
   }
   if (moving) [self setNeedsDisplayInRect:_bezel];
}
- (void)startRefresh {
   if (_refresh || !self.window) return;
   __weak PanelView *weak = self;
   _escape = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown handler:^NSEvent *(NSEvent *e) {
      PanelView *view = weak;   /* strong until this returns: the host may destroy the editor inside its answer */
      return view ? [view escape:e] : e;
   }];
   if (@available(macOS 14.0, *)) {
      CADisplayLink *link = [self displayLinkWithTarget:self selector:@selector(tick:)];
      link.preferredFrameRateRange = CAFrameRateRangeMake(30, 120, 60);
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
/* Esc lets go of whatever the panel holds, else closes the editor, as in Mono Track. A monitor sees it whatever has the
 * window's keys; Esc in a text field, or with a modifier, passes by. */
- (NSEvent *)escape:(NSEvent *)e {
   const NSEventModifierFlags mods = NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption | NSEventModifierFlagShift;
   if (e.keyCode != XK_ESCAPE || e.modifierFlags & mods || !self.window || e.window != self.window) return e;
   if ([self.window.firstResponder isKindOfClass:NSText.class]) return e;
   if (e.isARepeat) return nil;   /* one press does one thing */
   if (_pin >= 0) { [self endPin:NO back:NO]; return nil; }   /* the pin goes back */
   BOOL held = _mouseBtn >= 0 || _dragKnob >= 0;
   for (int b = 0; b < XB_COUNT && !held; ++b) held = xk_down(&_xk, b) != 0;
   if (held) { [self letKeysGo]; return nil; }
   NSWindow *w = self.window;   /* touch nothing of self after closing: the host may destroy the editor inside it */
   if (mx_ui_close_by_window(_p) && w.styleMask & NSWindowStyleMaskClosable) { [w performClose:nil]; return nil; }
   return mx_ui_close(_p) ? nil : e;
}

/* ---- keys -------------------------------------------------------------------------------------------------------------- */

- (void)applyOut:(const XkOut *)o {
   for (int i = 0; i < o->n; ++i) {
      mx_ui_button(_p, o->e[i].button, o->e[i].down != 0);
      [self setNeedsDisplayInRect:[self redrawOf:o->e[i].button]];
   }
}
- (void)letKeysGo {
   XkOut o = {0};
   xk_release_all(&_xk, &o);
   _mouseBtn = -1;
   if (_dragKnob >= 0) mx_ui_touch(_p, false);
   [self scrollRests];
   _dragKnob = _scrollKnob = -1;
   [self applyOut:&o];
}
- (BOOL)feed:(NSEvent *)e down:(BOOL)down {
   XkOut o = {0};
   const int cc = (e.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl)) != 0;
   const int handled = xk_key(&_xk, e.keyCode, down, down && e.isARepeat, cc, &o);
   [self applyOut:&o];
   return handled != 0;
}
- (void)keyDown:(NSEvent *)e { if (![self feed:e down:YES]) [super keyDown:e]; }
- (void)keyUp:(NSEvent *)e { if (![self feed:e down:NO]) [super keyUp:e]; }
/* Shift is a key of the panel, and arrives as a change of flags only. macOS tells nobody of a key let go while Cmd is down. */
- (void)flagsChanged:(NSEvent *)e {
   const NSEventModifierFlags f = e.modifierFlags;
   const int code = e.keyCode;
   if (f & NSEventModifierFlagCommand) { [self letKeysGo]; [super flagsChanged:e]; return; }
   if (code != XK_SHIFT && code != XK_RSHIFT) { [super flagsChanged:e]; return; }
   XkOut o = {0};
   const int shift = (f & NSEventModifierFlagShift) != 0;
   if (_xk.key[code]) xk_key(&_xk, code, 0, 0, 0, &o);   /* that one let go, though the other may still hold the flag */
   else if (shift) xk_key(&_xk, code, 1, 0, 0, &o);
   [self applyOut:&o];
   if (!shift)
      for (int i = 0; i < 2; ++i) {
         const int c = i ? XK_RSHIFT : XK_SHIFT;
         if (_xk.key[c]) { xk_key(&_xk, c, 0, 0, 0, &o); [self applyOut:&o]; }
      }
}
/* Does not make the window key: the editor takes keys only once its window has the focus. */
- (void)takeKeys { if (self.window && self.window.firstResponder != self) [self.window makeFirstResponder:self]; }
- (void)windowResigned:(NSNotification *)n { (void)n; [self endPin:NO back:NO]; [self letKeysGo]; }
- (void)windowBecameKey:(NSNotification *)n { (void)n; [self takeKeys]; }
- (void)windowClosing:(NSNotification *)n { (void)n; [self closeEditing]; }
- (void)appResigned:(NSNotification *)n { (void)n; [self endPin:NO back:NO]; [self letKeysGo]; }

/* ---- mouse ------------------------------------------------------------------------------------------------------------- */

- (NSPoint)pointOf:(NSEvent *)e { return [self convertPoint:e.locationInWindow fromView:nil]; }
- (int)capAt:(NSPoint)p {
   for (int b = 0; b < XB_COUNT; ++b) if (NSPointInRect(p, _cap[b])) return b;
   return -1;
}
- (int)dialAt:(NSPoint)p {
   for (int n = 0; n <= XN_COUNT; ++n) if (NSPointInRect(p, _dial[n])) return n;
   return -1;
}
/* A twist belongs to the step it made locks on when it began: a held trig's, or the one STEP RECORDING enters. When that
 * changes (the key let go, another held, a window opened), the rest of the twist does nothing, so a drag going on or a
 * trackpad's glide cannot spill from a lock into the kit's value, or from the kit's value into a lock (as Mono Track's
 * and Mono Super's editors; the user's, 0.20.2). A drag is over then; a scroll until the next one begins. */
- (void)checkHolds {
   const int s = mx_ui_lock_step(_p);
   if (_dragKnob >= XN_DATA_A && _dragKnob <= XN_DATA_H && !_dragDead && s != _dragStep) {
      _dragDead = _dragTurned = YES;   /* its release is no click either */
      mx_ui_touch(_p, false);
   }
   if (s != _scrollStep) { [self scrollRests]; _scrollDead = YES; }
}
/* How many times slower than the unit's encoder a knob turns under the hand: 1 for a knob of many values. A list of five
 * (four clicks an entry) would be over in 48 points of a drag, a switch in 12, ASSIGN's PAGE in 24. */
- (double)gear:(int)knob {
   int clicks = 1;
   const int n = mx_ui_knob_values(_p, knob, &clicks);
   return n < 2 ? 1 : fmax(1, fmin(kSpan / n, kMost) / (clicks * kClick));
}
- (void)mouseDown:(NSEvent *)e {
   [self takeKeys];
   const NSPoint p = [self pointOf:e];
   if (_mouseBtn >= 0 || _dragKnob >= 0) return;
   const BOOL ctrl = (e.modifierFlags & NSEventModifierFlagControl) != 0;   /* a ctrl-click is a right-click */
   if (_pin >= 0) {   /* a loose pin: a press where it can point drops it there, elsewhere it does nothing */
      if (ctrl) { [self rightPin:p]; return; }
      [self movePin:p];
      if (_pinOver != XPIN_NONE) [self endPin:YES back:(e.modifierFlags & NSEventModifierFlagOption) != 0];
      return;
   }
   _routePoint = p;
   for (int l = 0; l < 3; ++l) {
      if (NSPointInRect(p, [self pinRect:l])) { if (ctrl) [self rightPin:p]; else [self startPin:l at:p loose:NO]; return; }
      if (_showRoutes && NSPointInRect(p, routeRect(l))) {
         [self scrollRests];
         mx_ui_route_jump(_p, l, _routes[l].available ? _routes[l].page : 0);
         [self tickAt:_tickNow];
         return;
      }
   }
   if (NSPointInRect(p, _about)) { [self openMenu]; return; }   /* the editor may be gone */
   for (int t = 0; t < 6; ++t)
      if (NSPointInRect(p, _meter[t])) { _mClip[t][0] = _mClip[t][1] = NO; [self setNeedsDisplayInRect:_meter[t]]; return; }   /* its clip lamps go out */
   const int b = [self capAt:p];
   if (b >= 0) {
      XkOut o = {0};
      xk_mouse(&_xk, b, 1, &o);
      _mouseBtn = b;
      [self applyOut:&o];
      return;
   }
   _dragKnob = [self dialAt:p];
   _lastY = p.y;
   _acc = 0;
   _dragTurned = _dragDead = NO;
   _dragStep = mx_ui_lock_step(_p);
   if (_dragKnob >= 0) { [self scrollRests]; mx_ui_touch(_p, true); }   /* held until the button is let go: one undo step */
   if (_dragKnob >= 0 && e.clickCount == 2) { mx_ui_knob_reset(_p, _dragKnob); _dragTurned = YES; }   /* its default; the release is no click */
}
- (void)mouseDragged:(NSEvent *)e {
   if (_pin >= 0) { if (!_pinLoose) [self movePin:[self pointOf:e]]; return; }
   [self checkHolds];
   if (_dragKnob < 0 || _dragDead) return;
   const double y = [self pointOf:e].y;
   _acc += _lastY - y;   /* up is clockwise */
   _lastY = y;
   const double step = kClick * [self gear:_dragKnob] * (e.modifierFlags & NSEventModifierFlagOption ? kFine : 1);
   const int clicks = (int)(_acc / step);
   if (!clicks) return;
   _acc -= clicks * step;
   _dragTurned = YES;
   mx_ui_turn(_p, _dragKnob, clicks * (e.modifierFlags & NSEventModifierFlagControl ? kPressed : 1));
}
- (void)mouseUp:(NSEvent *)e {
   _routePoint = [self pointOf:e];
   if (_pin >= 0) {   /* let go where it points, it stays; anywhere else it goes back. Option: the LFO's page after (the user's) */
      if (_pinLoose) return;
      [self movePin:[self pointOf:e]];
      [self endPin:_pinOver != XPIN_NONE back:(e.modifierFlags & NSEventModifierFlagOption) != 0];
      return;
   }
   if (_mouseBtn >= 0) {   /* let go wherever the pointer is by now */
      XkOut o = {0};
      xk_mouse(&_xk, _mouseBtn, 0, &o);
      _mouseBtn = -1;
      [self applyOut:&o];
   }
   if (_dragKnob >= 0 && !_dragTurned) mx_ui_knob_click(_p, _dragKnob);   /* a click: the held step's lock of it goes, or one is made at the kit's value */
   if (_dragKnob >= 0) mx_ui_touch(_p, false);
   _dragKnob = -1;
}
/* How far the fingers or the wheel went, up positive: macOS inverts it for natural scrolling, which a knob does not follow.
 * The glide goes on as the fingers went, whatever its own events say. */
- (double)scrolled:(NSEvent *)e {
   const double dy = e.scrollingDeltaY * (e.hasPreciseScrollingDeltas ? 1 : 8);
   if (dy && e.momentumPhase == NSEventPhaseNone) _scrollFlip = e.directionInvertedFromDevice;
   return _scrollFlip ? -dy : dy;
}
- (void)scrollWheel:(NSEvent *)e {
   const double px = [self scrolled:e];
   const BOOL wheel = e.phase == NSEventPhaseNone && e.momentumPhase == NSEventPhaseNone;
   if (e.phase == NSEventPhaseBegan || e.phase == NSEventPhaseMayBegin || (wheel && fabs(_tickNow - _scrollLast) > kScrollRest)) {   /* another scroll: it is of the step held now (fabs: a test's clock may go back) */
      [self scrollRests];
      _scrollDead = NO;
      _scrollStep = mx_ui_lock_step(_p);
   }
   _scrollLast = _tickNow;
   [self checkHolds];
   if (_dragKnob >= 0 || px == 0 || _scrollDead) return;
   const int n = [self dialAt:[self pointOf:e]];
   if (n < 0) return;
   if (n != _scrollKnob || e.phase == NSEventPhaseBegan) { [self scrollRests]; _scrollKnob = n; _scrollAcc = 0; }
   _scrollAcc += px / (kScrollClick * [self gear:n] * (e.modifierFlags & NSEventModifierFlagOption ? kFine : 1));
   if (_scrollHeld) _scrollUntil = _tickNow + kScrollRest;   /* still turning */
   const int clicks = (int)_scrollAcc;
   if (!clicks) return;
   _scrollAcc -= clicks;
   if (!_scrollHeld) { _scrollHeld = YES; _scrollUntil = _tickNow + kScrollRest; mx_ui_touch(_p, true); }
   mx_ui_turn(_p, n, clicks * (e.modifierFlags & NSEventModifierFlagControl ? kPressed : 1));
}
- (void)scrollRests { if (_scrollHeld) { _scrollHeld = NO; mx_ui_touch(_p, false); } }

/* ---- the pin: an LFO's PAGE and DEST, dragged from its LED onto what a DATA ENTRY knob turns (0.20.0, as Mono Track's) ---- */

/* Taken at an LFO key's LED, by a drag or by a right-click (then it follows the pointer with no button held, until a press
 * drops it, or a right-click or Esc puts it back). It points at a DATA ENTRY knob or that knob's tile on the screen, for what
 * the knob turns on the page shown, or at PTCH; the page keys' computer keys work meanwhile, [ and ] too. */
- (NSRect)pinRect:(int)l { return NSInsetRect(_led[XL_PAGE_SYN + 4 + l], -5, -5); }
- (NSRect)pitchRect { return NSMakeRect(806, 21, 44, 18); }   /* right of DATA ENTRY's name, while a pin is out */
- (NSRect)tileRect:(int)k {   /* knob k's tile on the screen, where paintMain: has it */
   const double u = _lcd.size.width / 128, th = _panel.g.main.song ? (kTileH - kGap) / 2 : kTileH;
   return NSMakeRect(_lcd.origin.x + (kGridX + (k & 3) * (kTileW + kGap)) * u, _lcd.origin.y + (kM + (k >> 2) * (th + kGap)) * u, kTileW * u, th * u);
}
- (NSArray *)pinRects { return @[[NSValue valueWithRect:[self pinRect:0]], [NSValue valueWithRect:[self pinRect:1]], [NSValue valueWithRect:[self pinRect:2]], [NSValue valueWithRect:[self pitchRect]]]; }
- (NSArray *)tileRects { NSMutableArray *a = [NSMutableArray new]; for (int k = 0; k < 8; ++k) [a addObject:[NSValue valueWithRect:[self tileRect:k]]]; return a; }
- (int)pinNow { return _pin; }       /* for a test */
- (int)pinOver { return _pinOver; }
- (void)resetCursorRects {
   if (_pin >= 0) [self addCursorRect:self.bounds cursor:NSCursor.closedHandCursor];
   else for (int l = 0; l < 3; ++l) [self addCursorRect:[self pinRect:l] cursor:NSCursor.openHandCursor];
   if (_showRoutes && _pin < 0) for (int l = 0; l < 3; ++l) [self addCursorRect:routeRect(l) cursor:NSCursor.pointingHandCursor];
}
/* What those rects say where the pointer is, at once: AppKit leaves the pointer alone while a button is down. */
- (void)pinCursor {
   NSCursor *cursor = _pin >= 0 ? NSCursor.closedHandCursor : NSCursor.arrowCursor;
   for (int l = 0; l < 3; ++l) if (_pin < 0 && NSPointInRect(_pinAt, [self pinRect:l])) cursor = NSCursor.openHandCursor;
   [cursor set];
}
- (void)aimPin {   /* where it is, is asked anew: the page, the track or a held trig may have changed under it */
   int over = XPIN_NONE;
   for (int k = 0; k < 8; ++k)
      if (NSPointInRect(_pinAt, _dial[XN_DATA_A + k]) || (_panel.g.has_main && NSPointInRect(_pinAt, [self tileRect:k]))) over = k;
   if (NSPointInRect(_pinAt, [self pitchRect])) over = XPIN_PTCH;
   _pinOver = mx_ui_pin_over(_p, over) ? over : XPIN_NONE;
}
- (void)startPin:(int)l at:(NSPoint)p loose:(BOOL)loose {
   if (!mx_ui_pin_take(_p, l)) return;   /* a window is open, or MIDI SEQ mode */
   [self scrollRests];
   _pin = l;
   _pinLoose = loose;
   _pinAt = p;
   _pinOver = XPIN_NONE;
   [self.window invalidateCursorRectsForView:self];
   [self pinCursor];
   self.needsDisplay = YES;
}
- (void)movePin:(NSPoint)p {
   if (_pin < 0) return;
   _pinAt = p;
   [self aimPin];
   self.needsDisplay = YES;   /* the whole view: its line crosses the panel */
}
- (void)letGoPin {
   _pin = -1;
   _pinLoose = NO;
   _pinOver = XPIN_NONE;
   [self.window invalidateCursorRectsForView:self];
   [self pinCursor];
   self.needsDisplay = YES;
}
- (void)endPin:(BOOL)keep back:(BOOL)back {
   if (_pin < 0) return;
   mx_ui_pin_end(_p, keep, back);
   [self letGoPin];
}
/* A right-click on an LFO's LED takes its pin with no button held. The next one, anywhere, puts it back, or takes another. */
- (void)rightPin:(NSPoint)p {
   const int was = _pin;
   _pinAt = p;
   [self endPin:NO back:NO];
   for (int l = 0; l < 3; ++l)
      if (l != was && NSPointInRect(p, [self pinRect:l])) { [self startPin:l at:p loose:YES]; break; }
}
- (void)rightMouseDown:(NSEvent *)e {
   const NSPoint p = [self pointOf:e];
   BOOL on = _pin >= 0 && _pinLoose;
   for (int l = 0; l < 3 && _pin < 0; ++l) on |= NSPointInRect(p, [self pinRect:l]);
   if (!on) { if (_pin < 0) [super rightMouseDown:e]; return; }   /* while one is dragged a right-click does nothing */
   [self takeKeys];
   [self rightPin:p];
}
- (void)mouseMoved:(NSEvent *)e {
   _routePoint = [self pointOf:e];
   if (_pin >= 0 && _pinLoose) [self movePin:_routePoint];
}
/* Its line from the LED to the pointer, a frame on what it points at, and PTCH, which no knob stands for. */
- (void)drawPin:(CGContextRef)g {
   const unsigned hue = kPage[4 + _pin];
   const BOOL knob = _pinOver >= 0 && _pinOver < 8, pitch = _pinOver == XPIN_PTCH;
   if (knob) {
      strokeRound(NSInsetRect(_dial[XN_DATA_A + _pinOver], -3, -3), 8, 1.5, C(hue, 1));
      if (_panel.g.has_main) strokeRound(NSInsetRect([self tileRect:_pinOver], -1, -1), 6, 2, C(hue, 1));
   }
   const NSRect led = _led[XL_PAGE_SYN + 4 + _pin], pt = [self pitchRect];
   CGContextSetStrokeColorWithColor(g, C(hue, 0.75).CGColor);
   CGContextSetLineWidth(g, 1.5);
   CGContextSetLineCap(g, kCGLineCapRound);
   CGContextBeginPath(g);
   CGContextMoveToPoint(g, NSMidX(led), NSMidY(led));
   CGContextAddLineToPoint(g, _pinAt.x, _pinAt.y);
   CGContextStrokePath(g);
   fillRound(pt, 5, C(pitch ? hue : PANEL, 1));   /* over the line */
   strokeRound(pt, 5, 1, C(hue, 1));
   drawText("PTCH", NSMakeRect(pt.origin.x, pt.origin.y + 3.5, pt.size.width, 12), 9, NSFontWeightSemibold, C(pitch ? DARK : TEXT, 1), NSTextAlignmentCenter);
   if (!pitch) fillRound(NSMakeRect(_pinAt.x - 4, _pinAt.y - 4, 8, 8), 4, C(hue, 1));
}

/* ---- the menu ---------------------------------------------------------------------------------------------------------- */

- (void)updateTrackingAreas {
   [super updateTrackingAreas];
   if (_over) [self removeTrackingArea:_over];
   _over = [[NSTrackingArea alloc] initWithRect:_about options:NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways owner:self userInfo:nil];
   [self addTrackingArea:_over];
   if (_moves) [self removeTrackingArea:_moves];   /* a loose pin follows the pointer */
   _moves = [[NSTrackingArea alloc] initWithRect:NSZeroRect options:NSTrackingMouseMoved | NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect owner:self userInfo:nil];
   [self addTrackingArea:_moves];
}
- (void)setHot:(BOOL)hot { if (hot != _hot) { _hot = hot; [self setNeedsDisplayInRect:_about]; } }
- (void)mouseEntered:(NSEvent *)e { if (e.trackingArea == _moves) _routePoint = [self pointOf:e]; else [self setHot:YES]; }
- (void)mouseExited:(NSEvent *)e { if (e.trackingArea == _moves) _routePoint = NSZeroPoint; else [self setHot:NO]; }
/* The version; the sizes, which resize this window, and the present one made the default; the unit's memory: a file of
 * its SysEx dumps read into it, and the kit memory by number. */
- (NSMenu *)sizeMenu {
   static const int sizes[5] = {50, 75, 100, 125, 150};
   mt_gui_read_settings();   /* another process may have changed them */
   const int now = percent(self.frame.size.width);
   const NSSize room = self.window.screen.visibleFrame.size, full = self.window.frame.size, view = self.frame.size;
   NSMenu *menu = [NSMenu new];
   menu.autoenablesItems = NO;
   [menu addItemWithTitle:[self aboutText] action:nil keyEquivalent:@""].enabled = NO;
   [menu addItem:NSMenuItem.separatorItem];
   for (int k = 0; k < 5; ++k) {
      NSMenuItem *m = [menu addItemWithTitle:[NSString stringWithFormat:@"%d%%", sizes[k]] action:@selector(pickSize:) keyEquivalent:@""];
      m.target = self;
      m.tag = sizes[k];
      m.state = sizes[k] == now ? NSControlStateValueOn : NSControlStateValueOff;
      m.enabled = !self.window.screen || sizes[k] == now || (MX_GUI_W * sizes[k] / 100 + full.width - view.width <= room.width
                                                             && MX_GUI_H * sizes[k] / 100 + full.height - view.height <= room.height);
   }
   [menu addItem:NSMenuItem.separatorItem];
   NSMenuItem *d = [menu addItemWithTitle:[NSString stringWithFormat:@"Set %d%% as Default Size", now] action:@selector(setDefaultSize:) keyEquivalent:@""];
   d.target = self;
   d.enabled = ![self sizeIsDefault];
   NSMenuItem *h = [menu addItemWithTitle:@"Hide Precise Values" action:@selector(hidePrecise:) keyEquivalent:@""];
   h.target = self;
   h.state = mt_ui_precise_hidden() ? NSControlStateValueOn : NSControlStateValueOff;
   [menu addItem:NSMenuItem.separatorItem];
   [menu addItemWithTitle:@"Import SysEx…" action:@selector(importSysex:) keyEquivalent:@""].target = self;
   {  /* the unit's SYSEX SEND, into a file: its four selections */
      static NSString *const pick[5] = {@"All…", @"The Kit Being Played…", @"The Pattern Playing and Its Kit…", @"The Songs, Their Patterns and Kits…", @"The User Waveforms…"};
      const int waves = mx_ui_waves(_p);
      NSMenu *sub = [NSMenu new];
      sub.autoenablesItems = NO;
      for (int k = 0; k < 5; ++k) {
         NSMenuItem *e = [sub addItemWithTitle:pick[k] action:@selector(exportSysex:) keyEquivalent:@""];
         e.target = self;
         e.tag = k;
         if (k == 4) e.enabled = waves > 0;
      }
      [sub addItem:NSMenuItem.separatorItem];
      static NSString *const range[3] = {@"Kits from… to…", @"Patterns from… to…, with Their Kits", @"Songs from… to…, with Their Patterns and Kits"};
      for (int k = 0; k < 3; ++k) {
         NSMenuItem *e = [sub addItemWithTitle:range[k] action:@selector(exportRange:) keyEquivalent:@""];
         e.target = self;
         e.tag = 1 + k;   /* XE_KIT, XE_PAT_KIT, XE_SONGS */
      }
      [menu addItemWithTitle:@"Export SysEx" action:nil keyEquivalent:@""].submenu = sub;
      NSMenuItem *erase = [menu addItemWithTitle:waves ? [NSString stringWithFormat:@"Erase User Waveforms (%d)", waves] : @"Erase User Waveforms" action:@selector(eraseWaves:) keyEquivalent:@""];
      erase.target = self;
      erase.enabled = waves > 0;
      [menu addItemWithTitle:@"Empty Reset…" action:@selector(emptyReset:) keyEquivalent:@""].target = self;
   }
   [menu addItem:NSMenuItem.separatorItem];
   [menu addItemWithTitle:[NSString stringWithFormat:@"Load Kit… (playing kit %d)", mx_ui_kit(_p) + 1] action:@selector(askKit:) keyEquivalent:@""].target = self;
   NSMenuItem *save = [menu addItemWithTitle:@"Save Kit As…" action:@selector(askKit:) keyEquivalent:@""];
   save.target = self;
   save.tag = 1;
   return menu;
}
- (void)openMenu {
   PanelView *me = self;   /* the host may destroy the editor while the menu is open */
   [self letKeysGo];       /* a key released while a menu is open never arrives */
   [[self sizeMenu] popUpMenuPositioningItem:nil atLocation:NSMakePoint(NSMinX(_about), NSMaxY(_about) + 2) inView:self];
   [me setHot:NO];   /* the pointer is where the menu was */
}
/* A larger window is moved as far as it takes to be on its screen, its title bar first. */
- (void)pickSize:(NSMenuItem *)m {
   NSWindow *w = self.window;
   if (!w) return;
   if (!mx_ui_resize(_p, (int)m.tag)) { NSBeep(); return; }
   if (!w.screen) return;
   const NSRect f = w.frame, v = w.screen.visibleFrame;
   const NSPoint o = {fmax(fmin(NSMinX(f), NSMaxX(v) - f.size.width), NSMinX(v)), fmin(fmax(NSMinY(f), NSMinY(v)), NSMaxY(v) - f.size.height)};
   if (!NSEqualPoints(o, f.origin)) [w setFrameOrigin:o];
}
- (void)setDefaultSize:(NSMenuItem *)m {
   (void)m;
   if (!saveSetting(kWidth, (unsigned)lround(self.frame.size.width))) {
      logLine(@"could not save the settings in ~/Library/" SETTINGS);
      NSBeep();
   }
   mx_gui_default_width();
   [self setNeedsDisplayInRect:_about];
}
/* What a knob does in real units, under its dial, and in the host's texts: every instance's, a setting kept in the file. */
- (void)hidePrecise:(NSMenuItem *)m {
   (void)m;
   const bool hide = !mt_ui_precise_hidden();
   mt_ui_hide_precise(hide);
   if (!saveSetting(kHide, hide)) { logLine(@"could not save the settings in ~/Library/" SETTINGS); NSBeep(); }
   [self setNeedsDisplayInRect:_bezel];
}
/* A file of the unit's SysEx dumps into its memory; what was taken, in words. */
- (NSString *)importSysexData:(NSData *)d { return [self importSysexData:d from:NULL verify:NO]; }
/* A place as it is typed: a number from 1, or a pattern as A01 to H16; -1: none given, or not one. kind: kit, pattern, song, slot. */
+ (int)place:(NSString *)typed kind:(int)kind {
   static const int most[4] = {128, 128, 24, 8};
   NSString *t = [typed stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet].uppercaseString;
   if (!t.length) return -1;
   const unichar c = [t characterAtIndex:0];
   if (kind == 1 && c >= 'A' && c <= 'H') { const int n = [t substringFromIndex:1].intValue; return n >= 1 && n <= 16 ? 16 * (c - 'A') + n - 1 : -1; }
   const int n = t.intValue;
   return n >= 1 && n <= most[kind] ? n - 1 : -1;
}
/* from: SYSEX RECEIVE's SPEC (four places, -1 a kind's own); verify: VERF. */
- (NSString *)importSysexData:(NSData *)d from:(const int *)from verify:(BOOL)verify {
   static NSString *const what[4] = {@"kit", @"pattern", @"song", @"global slot"};
   int n[7] = {0};
   if (d.length) mx_ui_sysex_import_to(_p, d.bytes, d.length, from, verify, n);
   NSMutableArray<NSString *> *parts = [NSMutableArray new];
   for (int k = 0; k < 4; ++k) if (n[k]) [parts addObject:[NSString stringWithFormat:@"%d %@%s", n[k], what[k], n[k] == 1 ? "" : "s"]];
   if (n[6]) [parts addObject:[NSString stringWithFormat:@"%d DigiPRO waveform%s", n[6], n[6] == 1 ? "" : "s"]];
   NSMutableString *s = [NSMutableString stringWithString:parts.count ? [NSString stringWithFormat:verify ? @"Good, and not stored: %@." : @"Taken into the memory: %@.", [parts componentsJoinedByString:@", "]]
                                                                     : verify ? @"No kit, pattern, song, global slot or waveform of a Monomachine in this file is good."
                                                                     : @"No kit, pattern, song, global slot or waveform of a Monomachine was taken from this file."];
   if (n[4]) [s appendFormat:@"\n%d dump%s refused: damaged, or of a version the unit does not take either.", n[4], n[4] == 1 ? " was" : "s were"];
   if (n[5]) [s appendFormat:@"\n%d other message%s of the unit's %s not read.", n[5], n[5] == 1 ? "" : "s", n[5] == 1 ? "is" : "are"];
   return s;
}
- (void)importSysex:(NSMenuItem *)m {
   (void)m;
   NSOpenPanel *panel = [NSOpenPanel openPanel];
   PanelView *me = self;   /* the host may destroy the editor while the panel is open: then its plug-in may be gone too */
   panel.message = @"A SysEx file from the unit. Its kits, patterns, songs and global slots replace those at the same places.";
   /* the unit's SYSEX RECEIVE modes: ORIG, SPEC with WRITE POS FROM, VERF */
   NSView *more = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 560, 64)];
   NSPopUpButton *mode = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(10, 34, 360, 26) pullsDown:NO];
   [mode addItemsWithTitles:@[@"To their own places", @"To places starting at the ones below", @"Verify only: store nothing"]];
   [more addSubview:mode];
   static NSString *const hint[4] = {@"kits from 1-128", @"patterns from A01", @"songs from 1-24", @"slots from 1-8"};
   NSTextField *field[4];
   for (int k = 0; k < 4; ++k) {
      field[k] = [[NSTextField alloc] initWithFrame:NSMakeRect(10 + 136 * k, 6, 130, 22)];
      field[k].placeholderString = hint[k];
      [more addSubview:field[k]];
   }
   panel.accessoryView = more;
   panel.accessoryViewDisclosed = YES;
   if ([panel runModal] != NSModalResponseOK || !me.superview) return;
   int from[4];
   for (int k = 0; k < 4; ++k) from[k] = [PanelView place:field[k].stringValue kind:k];
   const NSInteger how = mode.indexOfSelectedItem;
   NSNumber *size = nil;
   [panel.URL getResourceValue:&size forKey:NSURLFileSizeKey error:nil];
   NSAlert *said = [NSAlert new];
   said.messageText = @"Import SysEx";
   said.informativeText = size.unsignedLongLongValue > 64u << 20 ? @"This file is too large to be the unit's SysEx dumps."   /* its whole memory is under two megabytes */
                                                                 : [me importSysexData:[NSData dataWithContentsOfURL:panel.URL] from:how == 1 ? from : NULL verify:how == 2];
   [said runModal];
}
/* The memory as a file of the unit's SysEx dumps (what: XE_..); what went, in words, or nil if it could not be written. */
- (NSString *)exportSysex:(int)what to:(NSURL *)url {
   static NSString *const name[5] = {@"kit", @"pattern", @"song", @"global slot", @"DigiPRO waveform"};
   int n[5] = {0};
   size_t size = 0;
   uint8_t *bytes = mx_ui_sysex_export_range(_p, what, _sendLo, _sendHi, &size, n);
   if (!bytes) return nil;
   const BOOL ok = [[NSData dataWithBytesNoCopy:bytes length:size freeWhenDone:YES] writeToURL:url atomically:YES];
   if (!ok) return nil;
   NSMutableArray<NSString *> *parts = [NSMutableArray new];
   for (int k = 0; k < 5; ++k) if (n[k]) [parts addObject:[NSString stringWithFormat:@"%d %@%s", n[k], name[k], n[k] == 1 ? "" : "s"]];
   if (what == XE_WAVES) return [NSString stringWithFormat:@"Written: %@.", [parts componentsJoinedByString:@", "]];
   return [NSString stringWithFormat:@"Written: %@.\nA kit and a song go as they were last saved; the kit being played was saved at its place first. The song being edited is not in the file unless it was saved (SONG, SAVE).", [parts componentsJoinedByString:@", "]];
}
- (void)eraseWaves:(NSMenuItem *)m {   /* the unit's ERASE ALL: the factory's waveforms again, after a question */
   (void)m;
   NSAlert *a = [NSAlert new];
   a.messageText = @"Erase User Waveforms";
   a.informativeText = @"Every DigiPRO waveform that was imported goes, and the factory's play in their places.";
   [a addButtonWithTitle:@"Erase"];
   [a addButtonWithTitle:@"Cancel"];
   PanelView *me = self;
   if ([a runModal] == NSAlertFirstButtonReturn && me.superview) mx_ui_waves_erase(_p);
}
- (void)emptyReset:(NSMenuItem *)m {   /* the unit's EMPTY RESET (its start-up menu), after a question */
   (void)m;
   NSAlert *a = [NSAlert new];
   a.messageText = @"Empty Reset";
   a.informativeText = @"Every kit, pattern, song and GLOBAL slot goes, and every setting is as in a new Mono Extra. The imported DigiPRO waveforms stay. The host's undo brings it all back.";
   [a addButtonWithTitle:@"Reset"];
   [a addButtonWithTitle:@"Cancel"];
   PanelView *me = self;
   if ([a runModal] == NSAlertFirstButtonReturn && me.superview) mx_ui_empty_reset(_p);
}
/* SYSEX SEND's RANGE: kits, patterns with their kits or songs with their patterns and kits, from one place to another. */
- (void)exportRange:(NSMenuItem *)m {
   static NSString *const ask[4] = {@"", @"Kits from and to (1-128)", @"Patterns from and to (A01-H16), with their kits", @"Songs from and to (1-24), with their patterns and kits"};
   const int what = (int)m.tag, kind = what - 1;
   PanelView *me = self;
   NSAlert *a = [NSAlert new];
   a.messageText = @"Export SysEx";
   a.informativeText = ask[what];
   NSView *box = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 200, 24)];
   NSTextField *lo = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 90, 22)], *hi = [[NSTextField alloc] initWithFrame:NSMakeRect(100, 0, 90, 22)];
   lo.placeholderString = @"from";
   hi.placeholderString = @"to";
   [box addSubview:lo];
   [box addSubview:hi];
   a.accessoryView = box;
   [a addButtonWithTitle:@"Export…"];
   [a addButtonWithTitle:@"Cancel"];
   a.window.initialFirstResponder = lo;
   if ([a runModal] != NSAlertFirstButtonReturn || !me.superview) return;
   const int from = [PanelView place:lo.stringValue kind:kind], to = hi.stringValue.length ? [PanelView place:hi.stringValue kind:kind] : from;
   if (from < 0 || to < from) { NSBeep(); return; }
   _sendLo = from;
   _sendHi = to;
   [self exportSysex:m];
   _sendLo = _sendHi = -1;
}
- (void)exportSysex:(NSMenuItem *)m {
   NSSavePanel *panel = [NSSavePanel savePanel];
   PanelView *me = self;   /* the host may destroy the editor while the panel is open */
   const int what = (int)m.tag;
   panel.nameFieldStringValue = @"Mono Extra.syx";
   panel.message = @"A SysEx file as the unit's SYSEX SEND makes it: it can be sent to a Monomachine or imported here.";
   if ([panel runModal] != NSModalResponseOK || !me.superview) return;
   NSString *said = [me exportSysex:what to:panel.URL];
   NSAlert *a = [NSAlert new];
   a.messageText = @"Export SysEx";
   a.informativeText = said ? said : @"The file could not be written.";
   [a runModal];
}
/* The kit memory by number, 1 to 128 as the unit counts them. */
- (BOOL)loadKitNumber:(int)n { return mx_ui_kit_load(_p, n - 1); }
- (BOOL)saveKitNumber:(int)n { return mx_ui_kit_save(_p, n - 1); }
- (void)askKit:(NSMenuItem *)m {
   const BOOL save = m.tag == 1;
   PanelView *me = self;
   NSAlert *ask = [NSAlert new];
   ask.messageText = save ? @"Save the kit being played as kit number" : @"Load kit number";
   ask.informativeText = save ? @"1 to 128. What that kit held becomes the UNDO KIT." : @"1 to 128. The kit played until now becomes the UNDO KIT.";
   NSTextField *field = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 80, 22)];
   field.integerValue = mx_ui_kit(_p) + 1;
   ask.accessoryView = field;
   [ask addButtonWithTitle:save ? @"Save" : @"Load"];
   [ask addButtonWithTitle:@"Cancel"];
   ask.window.initialFirstResponder = field;
   if ([ask runModal] != NSAlertFirstButtonReturn || !me.superview) return;
   const int n = (int)field.integerValue;
   if (!(save ? [me saveKitNumber:n] : [me loadKitNumber:n])) NSBeep();   /* no such number */
}

/* ---- window life ------------------------------------------------------------------------------------------------------- */

- (void)viewWillMoveToWindow:(NSWindow *)w {
   NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
   if (self.window) {
      [nc removeObserver:self name:NSWindowDidResignKeyNotification object:self.window];
      [nc removeObserver:self name:NSWindowDidBecomeKeyNotification object:self.window];
      [nc removeObserver:self name:NSWindowWillCloseNotification object:self.window];
      [nc removeObserver:self name:NSApplicationDidResignActiveNotification object:nil];
   }
   if (!w) { [self closeEditing]; [self stopRefresh]; }
}
- (void)viewDidMoveToWindow {
   if (!self.window) return;
   NSNotificationCenter *nc = NSNotificationCenter.defaultCenter;
   [nc addObserver:self selector:@selector(windowResigned:) name:NSWindowDidResignKeyNotification object:self.window];
   [nc addObserver:self selector:@selector(windowBecameKey:) name:NSWindowDidBecomeKeyNotification object:self.window];
   [nc addObserver:self selector:@selector(windowClosing:) name:NSWindowWillCloseNotification object:self.window];
   [nc addObserver:self selector:@selector(appResigned:) name:NSApplicationDidResignActiveNotification object:nil];
   [self startRefresh];
   [self takeKeys];   /* the window may be key already */
}
/* The window is going away: no button stays held. */
- (void)closeEditing {
   [self endPin:NO back:NO];
   [self letKeysGo];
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
   const BOOL mid = (mods & NSEventModifierFlagOption) != 0, shift = _liveShift |= (mods & NSEventModifierFlagShift) != 0;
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
   if (_resizedAt) mx_ui_resized(_p);
   _resizedAt = 0;
}
@end

/* ---- what the plug-in calls -------------------------------------------------------------------------------------------- */

void *mx_gui_create(const clap_plugin_t *p) { return (__bridge_retained void *)[[PanelView alloc] initWithPlugin:p]; }
void mx_gui_destroy(void *gui) {
   PanelView *v = (__bridge_transfer PanelView *)gui;
   [v closeEditing];
   [v stopRefresh];
   [NSNotificationCenter.defaultCenter removeObserver:v];
   [v removeFromSuperview];
}
void mx_gui_set_parent(void *gui, void *ns_view) { [(__bridge NSView *)ns_view addSubview:(__bridge PanelView *)gui]; }
void mx_gui_set_size(void *gui, uint32_t w, uint32_t h) {
   PanelView *v = (__bridge PanelView *)gui;
   [v setFrameSize:NSMakeSize(w, h)];
   [v setBoundsSize:NSMakeSize(MX_GUI_W, MX_GUI_H)];   /* everything is laid out in these units */
   [v updateTrackingAreas];
   v.needsDisplay = YES;
   [v holdEdges];
}
int mx_gui_dragged(void *gui, bool w, bool h) { return [(__bridge PanelView *)gui draggedWidth:w height:h]; }
void mx_gui_resized(void *gui) { [(__bridge PanelView *)gui resized]; }
void mx_gui_show(void *gui) {
   PanelView *v = (__bridge PanelView *)gui;
   v.hidden = NO;
   [v startRefresh];
   [v takeKeys];   /* hiding gave them up */
}
void mx_gui_hide(void *gui) {
   PanelView *v = (__bridge PanelView *)gui;
   [v closeEditing];
   [v stopRefresh];
   v.hidden = YES;
}
