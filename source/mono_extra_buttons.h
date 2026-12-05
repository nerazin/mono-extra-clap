/* Mono Extra: the panel's buttons, knobs and LEDs by number. Shared by the keyboard map (mono_extra_keys.h), the panel's
 * drawing (mono_extra_gui.m) and the unit's front end (mono_extra_unit.h). The panel is the tabletop SFX-60's. */
#ifndef MONO_EXTRA_BUTTONS_H
#define MONO_EXTRA_BUTTONS_H

enum {
   XB_TRACK1, XB_TRACK6 = XB_TRACK1 + 5,
   XB_TRIG1, XB_TRIG16 = XB_TRIG1 + 15,
   XB_FUNCTION, XB_TEMPO, XB_KIT, XB_PATTERN,        /* KIT/SONG and PATTERN/SONG */
   XB_YES, XB_NO, XB_LEFT, XB_RIGHT, XB_UP, XB_DOWN,
   XB_BANKGROUP, XB_BANK_A, XB_BANK_D = XB_BANK_A + 3,   /* A/E, B/F, C/G, D/H */
   XB_REC, XB_PLAY, XB_STOP, XB_SCALE, XB_TRIGSEL,
   XB_PAGE_PREV, XB_PAGE_NEXT,                       /* the two DATA PAGE keys */
   XB_PAGE_SYN, XB_PAGE_LFO3 = XB_PAGE_SYN + 6,      /* a data page directly (SYN AMP FILT EFX LFO1 LFO2 LFO3): the plug-in's own,
                                                        drawn as the page LEDs' names */
   XB_COUNT
};

/* Knobs: LEVEL, then DATA ENTRY A-H. An editor reports a turn in the unit's steps (an encoder's clicks), signed. */
enum { XN_LEVEL, XN_DATA_A, XN_DATA_H = XN_DATA_A + 7, XN_COUNT, XN_MASTER = XN_COUNT /* MASTER VOLUME, the plug-in's parameter */ };

/* LEDs. A track's and a trig's are two-coloured: 0 unlit, 1 green, 2 red, 3 yellow (both). The others 0 unlit, 1 lit.
 * A blinking one is switched by the front end. */
enum {
   XL_TRACK1, XL_TRACK6 = XL_TRACK1 + 5,
   XL_TRIG1, XL_TRIG16 = XL_TRIG1 + 15,
   XL_PAGE_SYN, XL_PAGE_LFO3 = XL_PAGE_SYN + 6,      /* the data page LEDs */
   XL_SCALE1, XL_SCALE4 = XL_SCALE1 + 3,             /* the track page LEDs beside SCALE (1:4 .. 4:4) */
   XL_TRIGSEL_AMP, XL_TRIGSEL_FILT, XL_TRIGSEL_LFO,  /* the trig track LEDs beside TRIG SELECT */
   XL_BANK_AD, XL_BANK_EH,                           /* BANK GROUP's two LEDs */
   XL_REC, XL_TEMPO,
   XL_PATTERN, XL_SONG,                              /* the sequencer mode LEDs beside PATTERN/SONG */
   XL_COUNT
};

enum { XLCD_W = 128, XLCD_H = 64 };   /* the LCD, one byte a pixel (0 unlit, 1 lit), rows from the top */

#endif
