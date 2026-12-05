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
#define PanelView MonoExtraPanelView_0_1_0

static const double kClick = 3;          /* points of a drag that make a click of a knob */
static const double kScrollClick = 8;    /* points of scroll that make one */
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
                  LED_RED = 0xff453a, LED_GREEN = 0x32d74b, LED_YELLOW = 0xffd60a, LCD_BG = 0x0d1a1c, LCD_ON = 0xd2f7ee, KNOB = 0x2f323a };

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

/* shortcut: no saved default size, add the sister's settings file when asked */
uint32_t mx_gui_default_width(void) { return MX_GUI_W; }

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
   Leg _leg[MAX_LEG];
   int _nleg;
   uint8_t _shown[XB_COUNT];   /* what was drawn as held */
   int _mouseBtn, _dragKnob, _scrollKnob;
   double _lastY, _acc, _scrollAcc;
   id _refresh;
   double _redrawAt, _resizedAt;
   /* a window dragged by its edge (Bitwig): see holdEdges */
   NSRect _liveFrame, _liveLast;
   int _liveSides, _liveEdges;
   BOOL _liveSeen, _liveShift, _liveMid, _scrollFlip;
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
   /* left column */
   [self knobN:XN_MASTER cx:80 cy:64];
   [self leg:"MASTER VOLUME" x:80 y:108 size:9 align:L_MID alpha:1];
   [self key:XB_TEMPO x:30 y:150 w:64 h:26 above:"TEMPO" below:"TAP"];
   [self ledL:XL_TEMPO x:104 y:159 w:8 h:8];
   [self key:XB_FUNCTION x:28 y:236 w:92 h:34 above:"FUNCTION" below:NULL];
   /* LCD, then LEVEL and DATA ENTRY */
   _bezel = NSMakeRect(166, 44, 400, 208);
   _lcd = NSMakeRect(174, 52, 384, 192);   /* 3 points a pixel */
   [self leg:"LEVEL" x:604 y:104 size:9 align:L_MID alpha:1];
   [self knobN:XN_LEVEL cx:604 cy:148];
   [self leg:"DATA ENTRY" x:763 y:30 size:9 align:L_MID alpha:1];
   for (int k = 0; k < 8; ++k) {
      const CGFloat cx = 670 + 62 * (k % 4), cy = 84 + 112 * (k / 4);
      [self knobN:XN_DATA_A + k cx:cx cy:cy];
      char c[2] = {(char)('A' + k), 0};
      [self leg:c x:cx y:cy + kDial + 4 size:9 align:L_MID alpha:0.8];
   }
   /* data pages */
   [self leg:"EDIT" x:962 y:14 size:9 align:L_MID alpha:0.8];
   for (int i = 0; i < 7; ++i) {
      [self capB:XB_PAGE_SYN + i x:916 y:36 + 24 * i w:94 h:18];
      [self ledL:XL_PAGE_SYN + i x:900 y:41 + 24 * i w:8 h:8];
   }
   [self leg:"DATA PAGE" x:956 y:224 size:9 align:L_MID alpha:0.8];
   [self capB:XB_PAGE_PREV x:902 y:242 w:52 h:26];
   [self capB:XB_PAGE_NEXT x:958 y:242 w:52 h:26];
   /* tracks */
   for (int t = 0; t < 6; ++t) {
      const CGFloat y = 14 + 46 * t;
      char s[12];
      snprintf(s, sizeof s, "TRACK %d", t + 1);
      [self ledL:XL_TRACK1 + t x:1026 y:y + 9 w:10 h:10];
      [self leg:s x:1042 y:y + 8 size:9 align:L_LEFT alpha:1];
      [self capB:XB_TRACK1 + t x:1100 y:y w:42 h:28];
      [self leg:"MUTE" x:1146 y:y + 9 size:8 align:L_LEFT alpha:0.7];
   }
   /* lower band, first row */
   [self key:XB_KIT x:20 y:308 w:56 h:26 above:"KIT/SONG" below:"GLOBAL"];
   [self key:XB_PATTERN x:20 y:362 w:56 h:26 above:"PATTERN/SONG" below:"POLY"];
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
   for (int i = 0; i < 16; ++i) {
      const CGFloat x = 16 + 72 * i;
      char s[4];
      snprintf(s, sizeof s, "%d", i + 1);
      [self ledL:XL_TRIG1 + i x:x + 17 y:422 w:22 h:8];
      [self capB:XB_TRIG1 + i x:x y:436 w:56 h:30];
      [self leg:s x:x + 28 y:470 size:9 align:L_MID alpha:0.9];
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
- (NSData *)ledStates { return [NSData dataWithBytes:_panel.led length:sizeof _panel.led]; }
- (NSValue *)lcdRect { return [NSValue valueWithRect:_lcd]; }
- (NSArray *)legends {
   NSMutableArray *a = [NSMutableArray new];
   for (int i = 0; i < _nleg; ++i) [a addObject:[NSValue valueWithRect:_leg[i].r]];
   return a;
}

/* ---- the view ---------------------------------------------------------------------------------------------------------- */

- (instancetype)initWithPlugin:(const clap_plugin_t *)p {
   if (!(self = [super initWithFrame:NSMakeRect(0, 0, MX_GUI_W, MX_GUI_H)])) return nil;
   _p = p;
   _mouseBtn = _dragKnob = _scrollKnob = -1;
   [self layout];
   mx_ui_panel(_p, CACurrentMediaTime(), &_panel);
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
   fillRound(NSMakeRect(162, 36, 408, 224), 4, C(DARK, 1));
   [C(LINE, 1) setFill];
   NSRectFill(NSMakeRect(5, 292, 1170, 1));
   NSRectFill(NSMakeRect(5, 413, 1170, 1));
   for (int i = 0; i < 4; ++i) NSRectFill(NSMakeRect((CGFloat[]){160, 572, 890, 1014}[i], 8, 1, 280));
   for (int i = 0; i < 4; ++i) NSRectFill(NSMakeRect((CGFloat[]){160, 446, 797, 1010}[i], 296, 1, 112));
   for (int i = 0; i < _nleg; ++i)
      if ([self wants:_leg[i].r]) drawText(_leg[i].t, _leg[i].r, _leg[i].size, NSFontWeightMedium, C(_leg[i].color, _leg[i].alpha), NSTextAlignmentCenter);
   if ([self wants:_bezel]) [self drawLcd:g];
   for (int n = 0; n <= XN_COUNT; ++n) if ([self wants:_dial[n]]) [self drawKnob:n context:g];
   for (int l = 0; l < XL_COUNT; ++l) if ([self wants:_led[l]]) [self drawLed:l context:g];
   for (int b = 0; b < XB_COUNT; ++b) if ([self wants:_cap[b]]) [self drawCap:b];
   if ([self focused]) strokeRound(self.bounds, 0, 1, C(ACCENT, 0.55));
}
- (void)drawLcd:(CGContextRef)g {
   fillRound(_bezel, 6, C(0x050607, 1));
   strokeRound(_bezel, 6, 1, C(LINE, 1));
   [C(LCD_BG, 1) setFill];
   NSRectFill(_lcd);
   const CGFloat s = _lcd.size.width / XLCD_W;
   CGContextSaveGState(g);
   CGContextSetShouldAntialias(g, false);   /* crisp square pixels */
   [C(LCD_ON, 1) setFill];
   for (int y = 0; y < XLCD_H; ++y)
      for (int x = 0; x < XLCD_W;) {
         if (!_panel.lcd[y * XLCD_W + x]) { ++x; continue; }
         int e = x;
         while (e < XLCD_W && _panel.lcd[y * XLCD_W + e]) ++e;   /* a run of lit pixels is one fill */
         NSRectFill(NSMakeRect(_lcd.origin.x + x * s, _lcd.origin.y + y * s, (e - x) * s, s));
         x = e;
      }
   CGContextRestoreGState(g);
}
- (void)drawKnob:(int)n context:(CGContextRef)g {
   const NSRect d = _dial[n];
   const CGPoint o = CGPointMake(NSMidX(d), NSMidY(d));
   const int v = _panel.knob[n];
   arc(g, o, 20, 0, 1, 2, C(LINE, 1));
   if (v >= 0) arc(g, o, 20, 0, v / 127.0, 2, C(ACCENT, 0.8));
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
   if (v) {   /* a glow */
      CGContextSetFillColorWithColor(g, C(color, 0.25).CGColor);
      CGContextFillEllipseInRect(g, NSInsetRect(r, -3, -3));
   }
   fillRound(r, rad, C(color, 1));
   strokeRound(r, rad, 1, v ? C(color, 1) : C(CAP_EDGE, 0.8));
}
- (void)drawCap:(int)b {
   const NSRect r = _cap[b];
   const BOOL down = xk_down(&_xk, b) != 0;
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
   const char *k = xk_label(b);   /* the computer key, faint, in the corner */
   const CGFloat h = page ? 10 : 10;
   drawText(k, NSMakeRect(r.origin.x + 3, NSMaxY(r) - h - 2, r.size.width - 6, h), 8, NSFontWeightRegular, C(down ? DARK : MUTED, 0.75),
            page || dir == 3 || dir == 4 ? NSTextAlignmentRight : NSTextAlignmentRight);
}

/* ---- the refresh ------------------------------------------------------------------------------------------------------- */

- (void)tick:(id)sender {
   (void)sender;
   const double now = CACurrentMediaTime();
   if (_resizedAt && now > _resizedAt + kResizePause) [self sizeSettled];
   if (_redrawAt && now > _redrawAt) { _redrawAt = 0; self.needsDisplay = YES; }
   if ([self focused] != _focus) { _focus = !_focus; self.needsDisplay = YES; }   /* its frame */
   mx_ui_panel(_p, now, &_panel);
   if (!_havePrev) {
      _havePrev = YES;
      self.needsDisplay = YES;
   } else {
      if (memcmp(_panel.lcd, _prev.lcd, sizeof _panel.lcd)) [self setNeedsDisplayInRect:_bezel];
      for (int l = 0; l < XL_COUNT; ++l)
         if (_panel.led[l] != _prev.led[l]) [self setNeedsDisplayInRect:NSInsetRect(_led[l], -4, -4)];
      for (int n = 0; n <= XN_COUNT; ++n)
         if (_panel.knob[n] != _prev.knob[n]) [self setNeedsDisplayInRect:_dial[n]];
   }
   _prev = _panel;
   for (int b = 0; b < XB_COUNT; ++b) {
      const uint8_t d = (uint8_t)(xk_down(&_xk, b) != 0);
      if (d != _shown[b]) { _shown[b] = d; [self setNeedsDisplayInRect:NSInsetRect(_cap[b], -3, -4)]; }
   }
}
- (void)startRefresh {
   if (_refresh || !self.window) return;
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
}

/* ---- keys -------------------------------------------------------------------------------------------------------------- */

- (void)applyOut:(const XkOut *)o {
   for (int i = 0; i < o->n; ++i) {
      mx_ui_button(_p, o->e[i].button, o->e[i].down != 0);
      [self setNeedsDisplayInRect:NSInsetRect(_cap[o->e[i].button], -3, -4)];
   }
}
- (void)letKeysGo {
   XkOut o = {0};
   xk_release_all(&_xk, &o);
   _mouseBtn = -1;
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
- (void)windowResigned:(NSNotification *)n { (void)n; [self letKeysGo]; }
- (void)windowBecameKey:(NSNotification *)n { (void)n; [self takeKeys]; }
- (void)windowClosing:(NSNotification *)n { (void)n; [self closeEditing]; }
- (void)appResigned:(NSNotification *)n { (void)n; [self letKeysGo]; }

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
- (void)mouseDown:(NSEvent *)e {
   [self takeKeys];
   const NSPoint p = [self pointOf:e];
   if (_mouseBtn >= 0 || _dragKnob >= 0) return;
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
}
- (void)mouseDragged:(NSEvent *)e {
   if (_dragKnob < 0) return;
   const double y = [self pointOf:e].y;
   _acc += _lastY - y;   /* up is clockwise */
   _lastY = y;
   const int clicks = (int)(_acc / kClick);
   if (!clicks) return;
   _acc -= clicks * kClick;
   mx_ui_turn(_p, _dragKnob, clicks);
}
- (void)mouseUp:(NSEvent *)e {
   (void)e;
   if (_mouseBtn >= 0) {   /* let go wherever the pointer is by now */
      XkOut o = {0};
      xk_mouse(&_xk, _mouseBtn, 0, &o);
      _mouseBtn = -1;
      [self applyOut:&o];
   }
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
   if (_dragKnob >= 0 || px == 0) return;
   const int n = [self dialAt:[self pointOf:e]];
   if (n < 0) return;
   if (n != _scrollKnob || e.phase == NSEventPhaseBegan) { _scrollKnob = n; _scrollAcc = 0; }
   _scrollAcc += px / kScrollClick;
   const int clicks = (int)_scrollAcc;
   if (!clicks) return;
   _scrollAcc -= clicks;
   mx_ui_turn(_p, n, clicks);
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
