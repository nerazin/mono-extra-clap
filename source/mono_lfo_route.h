/* The editor's three LFO destinations. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_LFO_ROUTE_H
#define MONO_LFO_ROUTE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
   uint8_t page, dest, depth;   /* PTCH 0, the seven knob pages 1-7, MIDI 8 */
   bool available;
   char name[16];
} MtLfoRoute;

/* A destination's movement after host modulation and assignments. Coordinates
 * use 0..12700 (hundredths of a knob step), in the dial's own scale. */
typedef struct {
   uint16_t from, to;
   uint32_t sources;
} MtLfoSpan;

/* PTCH has its range on the source's DEST knob. Unused slots can also be
 * inspected there. Zero-depth assignments can be traced without a badge. */
static inline bool mt_lfo_highlight(const MtLfoRoute routes[3], unsigned hot, int page, int dest) {
   for (int l = 0; l < 3; ++l) if ((hot >> l) & 1) {
      const MtLfoRoute *r = &routes[l];
      if (r->page && r->available) {
         if (r->page == page && r->dest == dest) return true;
      } else if (page == 5 + l && dest == 1) return true;
   }
   return false;
}

/* Keep the dial the same size as a modulated DPTH passes through zero. */
static inline bool mt_lfo_assigned(const MtLfoRoute routes[3], int page, int dest) {
   for (int l = 0; l < 3; ++l)
      if (routes[l].available && routes[l].page == page && routes[l].dest == dest) return true;
   return false;
}

/* A control may have all three sources. Pitch has a range in place of a control. */
static inline unsigned mt_lfo_sources(const MtLfoRoute routes[3], int page, int dest) {
   unsigned mask = 0;
   for (int l = 0; l < 3; ++l) {
      const MtLfoRoute *r = &routes[l];
      if (r->available && r->depth && r->page == page && r->dest == dest) mask |= 1u << l;
   }
   return mask;
}

#endif
