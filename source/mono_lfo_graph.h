/* The small LFO graphs on the editor's tabs and keys. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_LFO_GRAPH_H
#define MONO_LFO_GRAPH_H

/* With INTL on, the left edge is the current phase. Project one cycle
 * forward from the actual countdown. Both the oscillator and the cuts
 * travel left. A held or stopped wave shows its level over one second. */
typedef struct {
   double phase, span;    /* oscillator cycles at the left edge and across the graph */
   double first, part;    /* first switch and open/closed interval, in graph widths */
   int32_t held;
   int mode;
   bool closed, pinned;
} LfoGate;

static LfoGate lfoGate(uint64_t timer, int32_t pos, int32_t inc, int mode, int32_t held, bool wasPinned) {
   if (!timer) return (LfoGate){0};
   const uint32_t step = (timer >> 32) & 0x7fffffff;
   const double reload = 0x78f00000, count = (int32_t)timer;
   const double hz = inc * (44100.0 / (384 * 8388608.0));
   const bool stopped = inc <= 0 || mode == 2 || (mode == 3 && pos >= 0x800000) || (mode == 4 && pos >= 0x400000);
   LfoGate g = {.phase = pos / 8388608.0, .span = stopped ? 0 : 1, .held = held, .mode = mode, .closed = timer >> 63};
   /* The fixed-point steps can straddle 4 Hz. Use hysteresis so the
    * waveform stays pinned while the gate slides over a fast oscillator. */
   g.pinned = !stopped && hz >= (wasPinned ? 3.9 : 4);
   if (mode == 2 || g.pinned) g.phase = 0;
   if (!step) { g.first = g.part = 2; return g; }

   /* A half period takes reload/step 96-sample ticks plus the tick
    * that flips the gate. Zoom in if more than five pulses would fit. */
   const double seconds = (reload / step + 1) * (96.0 / 44100);
   g.part = seconds * (stopped ? 1 : hz);
   if (g.part < 0.1) { g.span *= 10 * g.part; g.part = 0.1; }
   if (seconds < 1.0 / 24) {
      /* Above 12 Hz align the preview to an opening edge to avoid flicker. */
      g.closed = false;
      g.first = g.part;
   } else {
      g.first = g.part * fmax(0, (count + step) / (reload + step));
   }
   return g;
}

/* Subpixel movement of either the wave or an edge can change the trace. */
static uint64_t lfoGateKey(LfoGate g) {
   if (!g.part) return 0;
   const double values[] = {g.phase, g.span, fmin(1, g.first), fmin(1, g.part)};
   uint64_t key = 16 + 2 * g.mode + g.closed;
   for (int i = 0; i < 4; ++i) key = (key << 10) | (uint64_t)round(values[i] * 512);
   return (key << 10) | (g.mode == 2 ? ((uint32_t)g.held + 0x800000u) >> 15 : 0);
}

/* An LFO wave at x (0..1 of its cycle), in units of full scale: mt_wave's shapes. */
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

typedef CGPoint (^LfoPoint)(double);

/* Preserve ONE and HALF endpoints instead of wrapping a finished wave. */
static double lfoLevel(LfoGate gate, int wave, double x, const int8_t *rnd) {
   if (!gate.part) return lfoShape(wave, x, rnd);
   if (gate.mode == 2) return gate.held / 8388608.0;
   double p = gate.phase + x * gate.span;
   if (gate.mode == 3 || gate.mode == 4) {
      const double end = gate.mode == 3 ? 1 : 0.5;
      if (p >= end) {
         if (wave == 4 || wave == 5 || wave == 10) return 0;
         if (wave == 8 || wave == 9) return end == 1 ? 0 : wave == 8 ? 1 : -1;
         p = end;
      }
   } else p -= floor(p);
   return lfoShape(wave, p, rnd);
}

/* Draw just the gated contour. Cut it vertically at the timer edges,
 * including edges between two of the 104 samples of the shape. */
static void drawLfoWave(CGContextRef ctx, NSRect g, LfoPoint at, LfoGate gate, double fast, NSColor *ink) {
   const double mid = NSMidY(g);
   CGContextSetLineWidth(ctx, 1);
   CGContextSetStrokeColorWithColor(ctx, C(MUTED, 0.5).CGColor);
   CGContextMoveToPoint(ctx, NSMinX(g), mid);
   CGContextAddLineToPoint(ctx, NSMaxX(g), mid);
   CGContextStrokePath(ctx);
   CGContextSetLineJoin(ctx, kCGLineJoinRound);
   CGContextSetLineCap(ctx, kCGLineCapRound);
   CGMutablePathRef path = CGPathCreateMutable();
   bool gap = gate.closed;
   double edge = gate.part ? gate.first : 2;
   CGPathMoveToPoint(path, NULL, NSMinX(g), gap ? mid : at(0).y);
   for (int i = 1; i <= 104; ++i) {
      const double x = fmin((double)i / 104, 0.9999);
      if (edge <= x) {
         const CGPoint p = at(gap ? edge : nextafter(edge, 0));
         CGPathAddLineToPoint(path, NULL, p.x, gap ? mid : p.y);
         CGPathAddLineToPoint(path, NULL, p.x, gap ? p.y : mid);
         gap = !gap;
         edge += gate.part;
      }
      const CGPoint p = at(x);
      CGPathAddLineToPoint(path, NULL, p.x, gap ? mid : p.y);
   }
   if (gate.part) {
      CGContextAddPath(ctx, path);
      CGContextAddLineToPoint(ctx, NSMaxX(g), mid);
      CGContextAddLineToPoint(ctx, NSMinX(g), mid);
      CGContextSetFillColorWithColor(ctx, C(PLUME, 0.32).CGColor);
      CGContextFillPath(ctx);
   }
   if (fast > 0) {
      CGContextAddPath(ctx, path);
      CGContextSetLineWidth(ctx, 3.5);
      CGContextSetStrokeColorWithColor(ctx, C(FAST, 0.3 * fast).CGColor);
      CGContextStrokePath(ctx);
   }
   CGContextAddPath(ctx, path);
   CGContextSetLineWidth(ctx, gate.part ? 1.25 : 1.5);
   CGContextSetStrokeColorWithColor(ctx, [ink blendedColorWithFraction:fast ofColor:C(FAST, 1)].CGColor);
   CGContextStrokePath(ctx);
   CGPathRelease(path);
}

static bool lfoRampStop(int mode, int wave, int32_t pos) {
   return mode == 4 && (wave == 8 || wave == 9) && pos == 0x400000;
}

/* The outline drops to zero at halfway. HALF stops on the tip just
 * before that drop, so take the left limit only for the dot and trail. */
static void drawLfoDot(CGContextRef ctx, LfoPoint at, double x, double hz, double trail, unsigned face, bool rampStop) {
   if (rampStop) x = nextafter(0.5, 0);
   const CGPoint p = at(x);
   CGContextSetFillColorWithColor(ctx, C(face, 1).CGColor);
   CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 3.75, p.y - 3.75, 7.5, 7.5));
   if (trail > 0) {
      const double tail = fmin(fmax(0.1 + hz * 0.12, 0.1), 0.45);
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
         const int start = i * T / K;
         for (int j = start; j <= T; ++j)
            if (j == start || qx[j] < qx[j - 1]) CGContextMoveToPoint(ctx, q[j].x, q[j].y);
            else CGContextAddLineToPoint(ctx, q[j].x, q[j].y);
         CGContextSetLineWidth(ctx, 1 + 3.5 * i / K);
         CGContextSetStrokeColorWithColor(ctx, C(PLUME, 0.16 * trail).CGColor);
         CGContextStrokePath(ctx);
      }
   }
   CGContextSetFillColorWithColor(ctx, C(VALUE, 1).CGColor);
   CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 2.5, p.y - 2.5, 5, 5));
}
#endif
