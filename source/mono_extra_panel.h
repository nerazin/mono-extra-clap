/* mono_extra_panel.h - what Mono Extra and its panel editor (mono_extra_gui.m) share.
 * The editor draws the panel and feeds it keys, clicks and turns; what the unit makes of them (the LCD, the LEDs)
 * is the front end's (mono_extra_unit.h). All of it on the main thread.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_EXTRA_PANEL_H
#define MONO_EXTRA_PANEL_H

#include <clap/clap.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "mono_extra_buttons.h"
#include "mono_extra_draw.h"
#include "mono_lfo_route.h"

/* What the editor writes on a TRIG key and under it (the plug-in's own): what the key stands for in the window shown. */
enum { XT_STEP, XT_ARP, XT_TRACK, XT_PATTERN, XT_LENGTH };
enum { XTF_DIM = 1,      /* past the pattern's or the rhythm's end; a track muted; a pattern with nothing; a length not reached */
       XTF_PLAY = 2,     /* the step playing */
       XTF_LIT = 4,      /* the one in use: STEP RECORDING's step, the pattern playing, the pattern's length */
       XTF_WAIT = 8,     /* about to change: the pattern next, a mute waiting for FUNCTION */
       XTF_SLIDE = 16, XTF_SWING = 32 };
typedef struct {
   uint8_t kind, flags;   /* XT_, XTF_ */
   uint8_t trigs;         /* XT_STEP: the step's trigs, as the unit's bits (AMP 1, FILT 2, LFO 4, NOTE OFF 8, trigless 0x40) */
   uint8_t locks;         /* XT_STEP: the data pages with a lock on the step, bit 0 SYN to 6 LFO3 */
   char label[6];         /* under the key: the step, the pattern, the track or the length it stands for */
   char text[10];         /* on it: the step's notes, the rhythm step's offset, the track's machine */
} XPad;

/* Where a track's sound comes from and where it goes, for the editor's row beside its TRACK key (the plug-in's own). */
typedef struct {
   char in[8];       /* an effect's INPUT as EDIT KIT names it (NEIBOR, INP A, INP B, INP A+B, BUS AB, BUS CD, BUS EF); "": a machine that takes none */
   int8_t from;      /* NEIBOR: the track it hears, 0-5 (track 1 hears track 3, the others the one before); -1 otherwise */
   uint8_t out;      /* OUT BUS: bit 0 AB, 1 CD, 2 EF */
   int8_t mono;      /* 6xMONO: the output the track has to itself, 0-5 for A-F, whatever OUT BUS says; -1 otherwise */
   int8_t channel;   /* MIDI SEQ mode: the MIDI track's channel 0-15, and nothing else is set; -1 otherwise */
   bool silent;      /* GND GND: no sound to route */
} XRoute;

/* An LFO as it runs, for its graph on the editor's LFO key (the plug-in's own, as Mono Track's LFO tabs). */
typedef struct {
   int32_t pos, inc;         /* its place in the cycle, 0..0x800000, and the step it moves by, 384 samples apart */
   int32_t hold_pos, hold;   /* HOLD: where its last trig sampled it (-1: none yet) and the value through INTL, full scale 0x800000 */
   int8_t wave, depth, mode; /* the wave played, 0-10; DPTH 0-127; TRIG as played: FREE TRIG HOLD ONE HALF */
   int8_t rnd[8];            /* RND's eight steps as last played, in 2^-7 of full scale */
} XLfo;

typedef struct {
   uint8_t lcd[XLCD_W * XLCD_H];   /* a byte a pixel, 0 or 1, rows from the top */
   uint8_t led[XL_COUNT];          /* as mono_extra_buttons.h says */
   int8_t knob[XN_COUNT + 1];      /* where a knob's pointer stands, 0-127, to draw it; -1: nothing under it now. [XN_MASTER] is always there */
   int8_t play;                    /* the TRIG key the playing step is under while a recording shows the trigs, -1 none (the editor's, not the unit's LEDs) */
   int8_t play_far;                /* the same while the step playing is in a bar the TRIG keys do not show: the unit's running light there, which looks like a trig */
   XGraph g;                       /* the LCD as drawn, for the editor to paint in colour (mono_extra_draw.h) */
   /* Each track's output since the last call, left and right, for the editor's meters (the plug-in's own): its largest sample
      and its RMS, full scale 1, over `heard` samples at 44.1 kHz; heard 0: no new ones (all 0). */
   float peak[6][2], rms[6][2];
   uint32_t heard;
   XPad pad[16];                   /* the TRIG keys */
   XRoute route[6];                /* the tracks' inputs and outputs; in MIDI SEQ mode the MIDI tracks' channels */
   XLfo lfo[3];                    /* the three LFOs of the track in focus (POLY: of the track that sounds) */
} XPanel;

/* Implemented by the plug-in. */
void mx_ui_button(const clap_plugin_t *p, int button, bool down);   /* XB_.. went down or up */
void mx_ui_turn(const clap_plugin_t *p, int knob, int clicks);      /* XN_.. turned by so many of an encoder's clicks, clockwise positive; XN_MASTER too */
void mx_ui_panel(const clap_plugin_t *p, double now, XPanel *out);  /* what the panel shows at the editor's clock `now` (seconds, any origin): call at every tick */
void mx_ui_panel_graphs(const clap_plugin_t *p, double now, XPanel *out, uint64_t intl[3]);  /* also return INTL for the three graphs */
bool mx_ui_held(const clap_plugin_t *p, int button);                /* the unit has it down */
int mx_ui_turns(const clap_plugin_t *p, int knob);                  /* the clicks a knob was turned by, in all (a test's) */
void mx_ui_touch(const clap_plugin_t *p, bool held);                /* a knob is held (a drag, a scroll until it rests): its turns until it is let go are one undo step */
void mx_ui_knob_click(const clap_plugin_t *p, int knob);            /* XN_DATA_.. clicked, not turned: on the held step, a lock at the kit's value, or its lock gone */
/* The pin (0.20.0), the plug-in's own, as Mono Track's: an LFO of the track in focus taken in hand and pointed at what a
   DATA ENTRY knob turns on the page shown, or at the pitch. Where it points is the LFO's PAGE and DEST, heard at once; kept
   when it is let go there (a knob's turn to the host; with a trig held or a step entered, that step's locks), else as it was. */
enum { XPIN_NONE = -1, XPIN_PTCH = 8 };                             /* what a pin is over: nothing, a DATA ENTRY knob 0-7, the pitch */
bool mx_ui_pin_take(const clap_plugin_t *p, int lfo);               /* LFO 0-2 in hand; false while a window is open or in MIDI SEQ mode */
bool mx_ui_pin_over(const clap_plugin_t *p, int over);              /* it is over this now: whether it can point there */
void mx_ui_pin_end(const clap_plugin_t *p, bool keep, bool back);   /* let go: kept where it points, or put back; back: the LFO's page is shown after */
int mx_ui_pin(const clap_plugin_t *p);                              /* the LFO in hand, -1 none (a state loaded meanwhile takes it away) */
typedef struct {
   MtLfoSpan lfo[8];
   int16_t host[8];  /* endpoint in 0..12700, -1 if not modulated */
} MxMotion;
bool mx_ui_lfo_routes(const clap_plugin_t *p, MtLfoRoute out[3], MxMotion *motion);
void mx_ui_route_jump(const clap_plugin_t *p, int l, int page);    /* the destination shown when the mouse went down */
int mx_ui_lock_step(const clap_plugin_t *p);                        /* the step a DATA ENTRY knob's turn would lock now (a held trig's, the one STEP RECORDING enters), -1: the kit's value */
int mx_ui_knob_values(const clap_plugin_t *p, int knob, int *clicks); /* how many values XN_.. has now and the clicks one takes (0: not known): the editor turns a short range slower */
void mx_ui_knob_reset(const clap_plugin_t *p, int knob);            /* XN_.. double-clicked: what it turns on the main screen goes to its default */
bool mx_ui_resize(const clap_plugin_t *p, int percent);             /* asks the host for the editor at this size; false if it won't */
void mx_ui_resized(const clap_plugin_t *p);                         /* the editor's new size has settled: the host should save it */
bool mx_ui_close(const clap_plugin_t *p);                           /* asks the host to close the editor; false if it won't */
bool mx_ui_close_by_window(const clap_plugin_t *p);                 /* the host's request_hide leaves its window button lit (Bitwig): close the window itself */
/* A .syx file's bytes: every kit, pattern, song, GLOBAL slot and DigiPRO waveform dump of the unit's in it goes to its
   own place. taken: how many kits, patterns, songs and slots; then how many such dumps were refused, how many other
   messages of the unit's were passed over, and how many waveforms were taken. */
void mx_ui_sysex_import(const clap_plugin_t *p, const uint8_t *bytes, size_t n, int taken[7]);
int mx_ui_waves(const clap_plugin_t *p);                            /* how many of the 64 Digibank places hold a user's waveform */
void mx_ui_waves_erase(const clap_plugin_t *p);                     /* all of them go: the factory's waveforms again */
void mx_ui_sysex_import_to(const clap_plugin_t *p, const uint8_t *bytes, size_t size, const int from[4], bool verify, int taken[7]);   /* SYSEX RECEIVE's SPEC and VERF */
uint8_t *mx_ui_sysex_export_range(const clap_plugin_t *p, int what, int lo, int hi, size_t *size, int count[5]);                       /* SYSEX SEND's RANGE */
void mx_ui_empty_reset(const clap_plugin_t *p);                     /* the unit's EMPTY RESET: every kit, pattern, song and GLOBAL slot as a new instance has them */
/* The memory as a .syx file's bytes, which the caller frees: the unit's SYSEX SEND and its four selections, and the user's
   DigiPRO waveforms (its DIGIPRO MGR's SEND ALL). count: how many kits, patterns, songs, slots and waveforms went. NULL:
   no memory for it. */
enum { XE_ALL, XE_KIT, XE_PAT_KIT, XE_SONGS, XE_WAVES };
uint8_t *mx_ui_sysex_export(const clap_plugin_t *p, int what, size_t *size, int count[5]);
int mx_ui_kit(const clap_plugin_t *p);                              /* the kit being played, 0-127 */
bool mx_ui_kit_load(const clap_plugin_t *p, int n);                 /* kit n of the memory is played, as KIT > LOAD; false: no such number */
bool mx_ui_kit_save(const clap_plugin_t *p, int n);                 /* the kit being played is saved as kit n under the name it has */

/* Mono Track's editor's settings, which this bundle shares: whether knobs read in real units too (the screen's values under
   the dials and the host's texts), and the settings file read again. */
bool mt_ui_precise_hidden(void);
void mt_ui_hide_precise(bool hide);
void mt_gui_read_settings(void);

/* The same for a test, which has only the bundle: p->get_extension(p, MX_PANEL_EXT). */
#define MX_PANEL_EXT "works.reconstruction.monoextra.panel/1"
typedef struct {
   void (*button)(const clap_plugin_t *p, int button, bool down);
   void (*turn)(const clap_plugin_t *p, int knob, int clicks);
   void (*panel)(const clap_plugin_t *p, double now, XPanel *out);
   bool (*held)(const clap_plugin_t *p, int button);
   int (*turns)(const clap_plugin_t *p, int knob);   /* the clicks a knob was turned by, in all, since the plug-in was made */
   /* The unit's memory as the unit lays it out, where the plug-in keeps the same thing: n bytes from a main-CPU address
      (the tempo 0x700000, the kit being played 0x700028, the kit memory 0x70059c, the patterns 0x716ae4). Each byte 0-255,
      or -1 where there is nothing of the plug-in's. For the lab's comparison with the unit. */
   void (*memory)(const clap_plugin_t *p, uint32_t address, uint32_t n, int16_t *out);
   void (*sysex)(const clap_plugin_t *p, const uint8_t *bytes, size_t n, int taken[7]);   /* mx_ui_sysex_import */
   void (*touch)(const clap_plugin_t *p, bool held);                                      /* mx_ui_touch */
   void (*knob_click)(const clap_plugin_t *p, int knob);                                  /* mx_ui_knob_click */
   void (*as_unit)(const clap_plugin_t *p);   /* start as the unit's EMPTY RESET leaves it (120.5 BPM, LEVEL 90), not the plug-in's 120.0 and 127; before anything runs */
   uint8_t *(*sysex_out)(const clap_plugin_t *p, int what, size_t *size, int count[5]);   /* mx_ui_sysex_export */
   int (*waves)(const clap_plugin_t *p);                                                  /* mx_ui_waves */
   void (*waves_erase)(const clap_plugin_t *p);                                           /* mx_ui_waves_erase */
   void (*empty_reset)(const clap_plugin_t *p);                                           /* mx_ui_empty_reset */
   void (*sysex_to)(const clap_plugin_t *p, const uint8_t *bytes, size_t size, const int from[4], bool verify, int taken[7]);   /* mx_ui_sysex_import_to */
   uint8_t *(*sysex_range)(const clap_plugin_t *p, int what, int lo, int hi, size_t *size, int count[5]);                       /* mx_ui_sysex_export_range */
   bool (*pin_take)(const clap_plugin_t *p, int lfo);                                     /* mx_ui_pin_take */
   bool (*pin_over)(const clap_plugin_t *p, int over);                                    /* mx_ui_pin_over */
   void (*pin_end)(const clap_plugin_t *p, bool keep, bool back);                         /* mx_ui_pin_end */
   int (*pin)(const clap_plugin_t *p);                                                    /* mx_ui_pin */
   int (*knob_values)(const clap_plugin_t *p, int knob, int *clicks);                     /* mx_ui_knob_values */
   int (*lock_step)(const clap_plugin_t *p);                                              /* mx_ui_lock_step */
} mx_panel_ext_t;

/* The editor (mono_extra_gui.m). Its natural size; any size of the same shape is drawn scaled. */
enum { MX_GUI_W = 1180, MX_GUI_H = 500 };
uint32_t mx_gui_default_width(void);   /* what the user set for new instances, or MX_GUI_W (the settings file) */
void *mx_gui_create(const clap_plugin_t *p);
void mx_gui_destroy(void *gui);
void mx_gui_set_parent(void *gui, void *ns_view);
void mx_gui_set_size(void *gui, uint32_t w, uint32_t h);
int mx_gui_dragged(void *gui, bool w, bool h);   /* as mt_gui_dragged: the sides this drag of the window has moved (1 width, 2 height), 0 no drag */
void mx_gui_resized(void *gui);   /* the host gave it a new size */
void mx_gui_show(void *gui);
void mx_gui_hide(void *gui);

#endif
