/* mono_extra_draw.h - Mono Extra: the screen as the front end drew it, for the editor to paint in colour.
 * The front end draws the unit's 128 x 64 LCD a pixel at a time (mono_extra_font.h, mono_extra_lcd.h), as the unit has it,
 * and the lab compares that with the unit. While it draws a panel's LCD it also lists what it drew: rectangles, lines,
 * texts in their fonts, and the widgets whole (a dial with its value, a window, a list's row), each with the role of what
 * it shows, and the main screen as its values. The editor paints that list, in LCD pixels as units, however it likes.
 * Shared by the front end and the editor. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_EXTRA_DRAW_H
#define MONO_EXTRA_DRAW_H

#include <stdint.h>

enum { XG_MAX = 1024, XG_CHARS = 4096 };   /* the 39 key scripts' busiest screen: 267 and 223 */

/* What an entry draws. x, y, w, h in LCD pixels; ink 1 lit, 0 unlit. */
enum {
   XG_FILL,      /* a rectangle */
   XG_FRAME,     /* a rectangle's outline, a pixel wide */
   XG_LINE,      /* from x, y to w, h */
   XG_INVERT,    /* what is in the rectangle so far, lit and unlit swapped */
   XG_TEXT,      /* text, its first cell's top left at x, y; font XF_FONT_.. or XG_FONT_..; a 0x7f in it is a small arrow;
                    a: a tint, 0 none, 1-8 a data page's colour (SYN AMP FILT EFX LFO1-3 MIDI) */
   XG_DIAL,      /* a knob's dial: middle x, y, a = its value x 100, 0 to 12700; font 1: its number in the middle, 2: the same
                    from -64 */
   XG_DOTS,      /* a dotted line, from x, y to w, h (one of them the same) */
   XG_RING,      /* the dial's circle alone, middle x, y */
   XG_BALL,      /* a list knob's disc with its slot, middle x, y; a: its place 0-6 (south-west, then 45 degrees on clockwise),
                    + XG_BALL_01 its 0 and 1 written beside it, + XG_BALL_TICK a tick over it */
   XG_SHEET,     /* a list's picture, 11 square at x, y; a: a line picked out */
   XG_WAVE,      /* an LFO's wave, 13 x 9 at x, y; a: XL wave */
   XG_SIGN,      /* the transport's sign, 5 square at x, y; a: XS_ */
   XG_HELP,      /* a picture of the controls a window uses, at x, y; a: XI_ */
   XG_WINDOW,    /* a window over the screen: x, y, w, h; a 0 plain, 1 a menu's (title bar 9 high), 2 titled (bar 7 high under a
                    tab two higher), 3 a page over the whole screen (bar 8 high); text: its title, in a page's "TITLE\tWHERE"
                    with where in it one is, or none */
   XG_ROW,       /* a list's row, x, y the text's top left, w wide; a: XR_ and a tint above them (x 256; 0 the window's own,
                    else 1 + a machine's family, see XG_TEXT); text ("03 - NAME": a place's number and what is in it) */
   XG_TRI,       /* a filled triangle in x, y, w, h pointing a: 0 right, 1 left, 2 up, 3 down; +4 an outline */
   XG_INFINITY,  /* the sign of infinity, 9 x 4 at x, y */
   XG_ICON,      /* a picture, in x, y, w, h; a: XJ_.. */
   XG_TABS,      /* a strip of tabs, x, y, w, h */
   XG_TAB,       /* a tab on it, x, y, w, h; a: 1 the one open; text */
   XG_MAIN,      /* the main screen, as XGraph.main and .cell say */
   /* what the windows are made of, for the editor alone: the LCD has them as pixels */
   XG_TILE,      /* a menu's entry, a picture over its name: its cell x, y, w, h (wider than twice its height: the name beside
                    the picture); a: XJ_ + XGT_; text */
   XG_GROUP,     /* a box of settings with its heading: x, y, w, h (the heading's line is above y); a: 1 the cursor is in it; text.
                    With no heading it is x, y, w, h itself */
   XG_FIELD,     /* a setting, its name and its value: x, y the name's top left, w, h the value's (under the name: the name is
                    a caption); a: XGF_; text "NAME\tVALUE", the name may be empty */
   XG_CHIP,      /* a switch or a choice as a key: x, y its text's top left, w wide; a: 1 on, 2 the cursor on it; text */
   XG_SCROLL,    /* where a list is: a bar at x, y, h high; w entries in all, a: the first shown + 256 x how many are */
   XG_NAME,      /* a name being written, a box a letter: x, y; w: the letters before the name (a place's number); a: the
                    cursor's letter, of the name; text */
   XG_SLOT,      /* a numbered place as a key: x, y, w, h; a: 1 the one in use, 2 the cursor on it; text */
   XG_LABEL,     /* a caption, small and faint: x, y its top left; a: the DATA ENTRY knob that sets what it names ('A'-'H') or 0;
                    w: 1 placed by its middle; h: 1 lit; text */
   XG_UNIT,      /* editor only, a precise value centred at x,y within width w */
   XG_COUNT
};
enum { XG_BALL_01 = 8, XG_BALL_TICK = 16 };
enum { XR_USED = 1, XR_CURSOR = 2, XR_CENTRED = 4, XR_EMPTY = 8, XR_STAR = 16 };   /* XG_ROW's: the entry in use; the cursor on it; its text in the middle; nothing kept there; kept and not used */
enum { XGF_CURSOR = 1, XGF_SWITCH = 2 };          /* XG_FIELD's: the cursor on it; ON or OFF, drawn as a switch */
enum { XGT_PICKED = 0x100, XGT_FAINT = 0x200 };   /* XG_TILE's: the cursor on it; the one open, the cursor in what it opened */
enum { XJ_LOAD, XJ_SAVE, XJ_MULTI, XJ_EDIT, XJ_ASSIGN, XJ_TRIG, XJ_CLEAR, XJ_VELOCITY, XJ_KEYS, XJ_ENVELOPE, XJ_CHIP,
       XJ_AUDIO, XJ_CONTROL, XJ_SEQ, XJ_STICK = 16 };   /* XG_ICON's; XJ_STICK + the ways drawn full: 1 right, 2 left, 4 up, 8 down */
enum { XI_LEVEL, XI_ARROWS, XI_FUNCTION, XI_TRIGS, XI_KNOBS };   /* XG_HELP's pictures: LEVEL, the arrows, FUNCTION, TRIG keys, DATA ENTRY */
enum { XS_STOP, XS_PLAY, XS_PAUSE, XS_REC };                      /* XG_SIGN's */

/* The LCD's fonts (mono_extra_font.h); then the tiny one a pixel further apart, and a pixel wider. */
enum { XF_FONT_SMALL, XF_FONT_TINY, XF_FONT_BIG, XF_FONT_WIDE, XF_FONT_BOLD, XF_FONT_HUGE };
enum { XG_FONT_LABEL = 16, XG_FONT_FAT, XG_CENTRED = 0x40, XG_BOLD = 0x80 };   /* + XG_CENTRED: placed by its middle; + XG_BOLD: drawn twice a pixel apart */

/* What a part of the screen is, for its colours. */
enum {
   XC_SCREEN,    /* the main screen */
   XC_WINDOW,    /* a window */
   XC_MESSAGE,   /* a message over everything */
   XC_SONG,      /* SONG MODE's panel */
   XC_NOTE,      /* a held trig's notes */
   XC_COUNT
};

typedef struct {
   uint8_t op, ink, role, font;
   int16_t x, y, w, h, a;
   uint16_t text;   /* where its text starts in XGraph.text; 0xffff none */
} XGOp;

/* A knob of the main screen's data page. */
enum { XGL_NONE, XGL_HELD, XGL_PLAYING };   /* parameter lock displayed in this tile */
enum { XGC_NONE, XGC_DIAL, XGC_LIST };   /* not used on this machine; a dial; a list's entry or a box */
typedef struct {
   uint8_t kind, shown, locked, bipolar;
   uint8_t picture, pic_arg;   /* a list's: XG_SHEET, XG_WAVE, XG_BALL or XG_FRAME (a box), and its a */
   int16_t value;              /* the dial's place x 100, 0 to 12700 */
   char name[12];              /* as the unit writes it */
   char number[24];            /* the value as the unit writes it */
   char precise[40];           /* what it does there, in real units ("1.2 kHz", "1/16"); empty if nothing or hidden */
} XGCell;

typedef struct {
   int16_t bpm, tenth;         /* the tempo as shown, its tenths */
   uint8_t ext;                /* the tempo is the host's or MIDI's: "EXT" */
   int8_t beat;                /* the beat of the bar playing, 0-3 (four to the bar from the start); -1 stopped */
   uint8_t rec, run, lit;      /* recording (2: STEP RECORDING); 0 stopped, 1 playing, 2 paused; the beat's flash */
   uint8_t level;              /* the track's LEVEL, 0-127 */
   uint8_t midi, song, page, track, poly;
   uint8_t kit;                /* 0-127 */
   char kit_name[12];
   int16_t now, next, chain;   /* patterns 0-127; next == now: none; chain -1: none */
   uint8_t song_row;           /* the pattern line is a song's row */
   char reps[8];               /* a song row's repeats left, as "02'"; empty while not shown */
   char machine[24];           /* the machine's name with 0x7f where the unit has its arrow, or "MIDI CH:n" */
   uint8_t machine_id;
} XGMain;

typedef struct {
   XGOp op[XG_MAX];
   int n, nt;
   uint8_t has_main;
   XGMain main;
   XGCell cell[8];
   char text[XG_CHARS];
} XGraph;

#endif
