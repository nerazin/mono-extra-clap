/* The small LFO graphs on the editor's tabs and keys. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_LFO_GRAPH_H
#define MONO_LFO_GRAPH_H

/* Keep a half-point grid on the 26-point tab. Two wave samples per column
 * preserve the old 104-segment path exactly when INTL is off. */
enum { LFO_COLUMNS = 52 };
typedef struct {
   uint64_t gaps;          /* columns where the trace falls to zero */
   bool closed, dense;     /* actual gate at the dot, gaps too fine to draw */
} LfoGate;

/* Project the current timer over one cycle at the present rates. A half
 * period takes count / step ticks plus the tick that flips the gate. There
 * are four 96-sample ticks per LFO step. The dot uses the actual switch,
 * including retriggers, even between two steps of the oscillator. */
static LfoGate lfoGate(uint64_t timer, int32_t pos, int32_t inc, int mode, double width) {
   LfoGate g = {.closed = (timer >> 63) != 0};
   if (!timer) return g;
   const uint32_t step = (timer >> 32) & 0x7fffffff;
   const double reload = 0x78f00000, count = (int32_t)timer;
   const bool stopped = inc <= 0 || (mode == 3 && pos >= 0x800000) || (mode == 4 && pos >= 0x400000);
   const double ticks = step ? reload / step + 1 : 0;
   const double part = ticks * inc / (4 * 8388608.0);   /* one open or closed interval in LFO cycles */
   if (!step || stopped || mode == 2 || inc * (44100.0 / (384 * 8388608.0)) >= 12) {
      /* HOLD, a stationary wave or a dot too fast to follow: show the
       * switch live. Above 12 Hz avoid flashing the entire graph. */
      g.dense = step && ticks < 44100.0 / (2 * 96 * 12);
      if (g.closed && !g.dense) g.gaps = UINT64_MAX;
   } else if (part * width < 1.5) {
      g.dense = true;
   } else {
      const double elapsed = fmin(0.999999, fmax(0, (reload - count) / (reload + step)));
      for (int i = 0; i < LFO_COLUMNS; ++i) {
         const double dx = (i + 0.5) / LFO_COLUMNS - pos / 8388608.0;
         if (g.closed != ((int)floor(elapsed + dx / part) & 1)) g.gaps |= UINT64_C(1) << i;
      }
   }
   return g;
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

/* A faint, uninterrupted wave shows where the oscillator keeps running
 * while INTL cuts the bright trace to the centre line. */
static void drawLfoWave(CGContextRef ctx, NSRect g, LfoPoint at, LfoGate gate, double fast, NSColor *ink) {
   const double mid = NSMidY(g);
   CGContextSetLineWidth(ctx, 1);
   CGContextSetStrokeColorWithColor(ctx, C(MUTED, 0.5).CGColor);
   CGContextMoveToPoint(ctx, NSMinX(g), mid);
   CGContextAddLineToPoint(ctx, NSMaxX(g), mid);
   CGContextStrokePath(ctx);
   CGContextSetLineJoin(ctx, kCGLineJoinRound);
   CGContextSetLineCap(ctx, kCGLineCapRound);
   enum { N = 2 * LFO_COLUMNS };
   CGPoint wave[N + 1];
   for (int i = 0; i <= N; ++i) wave[i] = at(fmin((double)i / N, 0.9999));
   if (gate.gaps) {
      CGContextAddLines(ctx, wave, N + 1);
      CGContextSetStrokeColorWithColor(ctx, C(PLUME, 0.38).CGColor);
      CGContextStrokePath(ctx);
   } else if (gate.dense) {
      /* Too many edges for the pixels. Show both limits and the range
       * between them without aliasing the gate to a slower rhythm. */
      CGContextAddLines(ctx, wave, N + 1);
      CGContextAddLineToPoint(ctx, NSMaxX(g), mid);
      CGContextAddLineToPoint(ctx, NSMinX(g), mid);
      CGContextSetFillColorWithColor(ctx, C(PLUME, 0.36).CGColor);
      CGContextFillPath(ctx);
      CGContextMoveToPoint(ctx, NSMinX(g), mid);
      CGContextAddLineToPoint(ctx, NSMaxX(g), mid);
      CGContextSetStrokeColorWithColor(ctx, C(PLUME, 1).CGColor);
      CGContextStrokePath(ctx);
   }
   CGMutablePathRef path = CGPathCreateMutable();
   bool gap = gate.gaps & 1;
   CGPathMoveToPoint(path, NULL, wave[0].x, gap ? mid : wave[0].y);
   for (int i = 1; i <= N; ++i) {
      const bool next = i < N ? (gate.gaps >> (i / 2)) & 1 : gap;
      /* At a simultaneous SQR or RND edge, close from the old value. */
      if (next != gap) CGPathAddLineToPoint(path, NULL, wave[i].x, gap ? mid : at(nextafter((double)i / N, 0)).y);
      gap = next;
      CGPathAddLineToPoint(path, NULL, wave[i].x, gap ? mid : wave[i].y);
   }
   if (fast > 0) {
      CGContextAddPath(ctx, path);
      CGContextSetLineWidth(ctx, 3.5);
      CGContextSetStrokeColorWithColor(ctx, C(FAST, 0.3 * fast).CGColor);
      CGContextStrokePath(ctx);
   }
   CGContextAddPath(ctx, path);
   CGContextSetLineWidth(ctx, gate.gaps ? 1.25 : 1.5);
   CGContextSetStrokeColorWithColor(ctx, [ink blendedColorWithFraction:fast ofColor:C(FAST, 1)].CGColor);
   CGContextStrokePath(ctx);
   CGPathRelease(path);
}

/* The plume ends at the last switch. It must not light the muted part of
 * the wave or bridge an edge. At very high gate rates only the dot moves. */
static void drawLfoDot(CGContextRef ctx, LfoPoint at, LfoGate gate, double mid, double x,
                       double hz, double trail, unsigned face) {
   CGPoint p = at(x);
   if (gate.closed) p.y = mid;
   CGContextSetFillColorWithColor(ctx, C(face, 1).CGColor);
   CGContextFillEllipseInRect(ctx, CGRectMake(p.x - 3.75, p.y - 3.75, 7.5, 7.5));
   if (trail > 0 && !gate.dense) {
      const double tail = fmin(fmax(0.1 + hz * 0.12, 0.1), 0.45);
      enum { K = 12, T = 36 };
      CGPoint q[T + 1];
      double qx[T + 1];
      q[T] = p;
      qx[T] = x;
      int first = T;
      for (int j = T - 1; j >= 0; --j) {
         qx[j] = x - tail * (1 - (double)j / T);
         if (qx[j] < 0) qx[j] += 1;
         if (((gate.gaps >> (int)(qx[j] * LFO_COLUMNS)) & 1) != gate.closed) break;
         first = j;
         q[j] = at(qx[j]);
         if (gate.closed) q[j].y = mid;
      }
      for (int i = 0; first < T && i < K; ++i) {
         CGContextBeginPath(ctx);
         const int start = MAX(first, i * T / K);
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
