/* mono_track_ui.h - what the plug-in and its Cocoa editor share.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_TRACK_UI_H
#define MONO_TRACK_UI_H

#include <clap/clap.h>
#include <stdatomic.h>
#include <stdint.h>
#include "mono_lfo_route.h"

/* edit: PAGE, DEST and DPTH of the step being edited, -1 for each kit value. NULL follows playback. */
MtLfoRoute mt_ui_lfo_route(const clap_plugin_t *p, int l, const int edit[3]);

enum {
   P_SYN = 0, P_AMP = 8, P_FILT = 16, P_EFX = 24, P_DTIM = 27, P_LFO = 32, P_LEVEL = 56,
   P_LPKEY, P_HPKEY, P_BEND, P_MTUNE, P_POLY, P_TRIG_SYN, P_TRIG_FILT, P_TRIG_LFO, P_LOCK_END,
   P_ASSIGN,             /* KIT ASSIGN: VEL rows 1 and 2, then KEY rows 1 and 2, each PAGE DEST ADD */
   P_BANK = P_ASSIGN + 12, P_PAT_NOW, P_NUMBER, NPARAM   /* the pattern asked for, 16 x BANK (A-H) + NUMBER (1-16), and PATTERN CHANGE:
                                                          * at its end (0) or now (1); 78 was PATTERN, A01-H16, before 0.21.0 */
};
enum { UI_STEPS = 64, UI_PAGE = 16, UI_LOCKS = 56, UI_VOICES = 6, UI_PATTERNS = 128, UI_CHORD = 5 };
void mt_ui_lfo_spans(const clap_plugin_t *p, const MtLfoRoute routes[3], MtLfoSpan out[UI_LOCKS]);
double mt_ui_mod_value(int id, double base, double mod);  /* SYN through LFO3 */
/* A step's trigs, the unit's masks (pattern + 8t + 0x30·bit): its trig byte has AMP 1, FILT 2, LFO 4, NOTE OFF 8 and
 * trigless 0x40, which a placed step keeps when its three trigs go (a note on ALL sets 0x47). */
enum { UI_AMP, UI_FILT, UI_LFO, UI_OFF, UI_NONE, UI_MASKS };
enum { UI_ALL = 0x47, UI_NO_PITCH = 0xff };
enum { UI_PAT_BYTES = UI_MASKS * 8 + 2 + UI_STEPS * (1 + UI_CHORD + UI_LOCKS) };   /* a pattern as a state (version 11) holds it */

/* Written by the editor or the audio thread, read by the other: all relaxed. */
typedef struct {
   _Atomic uint64_t mask[UI_MASKS];           /* the steps with each trig */
   _Atomic int8_t length, speed;              /* SCALE SETUP: 2-64 steps; 1X 2X 3/4X 3/2X */
   _Atomic uint8_t pitch[UI_STEPS];           /* each step's note, UI_NO_PITCH for none (pitchless) */
   _Atomic uint8_t chord[UI_STEPS][UI_CHORD]; /* more notes on a step, played in POLY; UI_NO_PITCH ends them */
   _Atomic int8_t lock[UI_STEPS][UI_LOCKS];   /* each step's locked values, -1 for none */
} MtPattern;

typedef struct {
   MtPattern pat[UI_PATTERNS];                /* A01-H16 */
   _Atomic uint8_t cur;                       /* the one playing, which the editor shows and edits */
   _Atomic uint8_t next;                      /* the one to play after it: cur unless a change waits for its end */
   _Atomic int8_t active[UI_LOCKS];           /* the lock sounding now, -1 for the kit value */
   _Atomic int step;                          /* the playing step, -1 when stopped */
   _Atomic float mod[NPARAM];                 /* the host's modulation amount */
   _Atomic float bpm, bar;                    /* the host's tempo, and its bar in whole notes */
   _Atomic uint32_t notes[UI_STEPS];          /* MIDI notes that landed on each step, counted */
   _Atomic uint32_t keys_in[8];               /* the last host notes, the newest at keys_count - 1 (mod 8): the key | the host's keys */
   _Atomic uint32_t keys_count;               /* held before it << 8, so a key played while another is down is a chord's */
   /* each LFO as it runs, on the track (POLY: the newest voice) */
   _Atomic int32_t lfo_pos[3];                /* place in the cycle, 0..0x800000 */
   _Atomic uint32_t lfo_route[3];             /* provenance and destination together, see control_frame */
   _Atomic uint64_t lfo_motion[3];            /* destination, contributors, pre-LFO and final words from one control frame */
   _Atomic uint64_t lfo_intl[3][UI_VOICES];  /* each voice's gate, timer step and countdown in one reading */
   _Atomic int32_t lfo_inc[3];                /* the step it moves by, 384 samples apart */
   _Atomic int8_t lfo_wave[3], lfo_depth[3];  /* the wave played (0-10) and DPTH, LFO modulation included */
   _Atomic int8_t lfo_rnd[3][8];              /* RND's eight steps, as last played, in 2^-7 of full scale */
   _Atomic int8_t lfo_mode[3];                /* TRIG as played: FREE TRIG HOLD ONE HALF */
   /* where each voice's last LFO trig sampled its LFO, newest voice first: POLY's voices holding keys, else one */
   _Atomic int8_t lfo_holds;                  /* how many voices below */
   _Atomic int32_t lfo_hold_pos[3][UI_VOICES]; /* place in the cycle, -1 before the voice's first trig */
   _Atomic int32_t lfo_hold_val[3][UI_VOICES]; /* the held value before INTL, full scale 0x800000 */
   /* live recording */
   _Atomic bool rec;                          /* REC is on: it records while the host plays, until it stops */
   _Atomic bool erase;                        /* ERASE is held */
   _Atomic int8_t rec_step;                   /* the step a turn is recorded on, the nearest */
   _Atomic int rec_hold;                      /* the knob held down, id << 8 | value, or -1 */
   _Atomic int8_t live[UI_LOCKS];             /* a value just recorded, to sound at once, or -1 */
   /* the copied trig: main thread only, kept while the plug-in lives, not saved */
   int clip_full, clip_bits, clip_pitch;
   uint8_t clip_chord[UI_CHORD];
   int8_t clip_lock[UI_LOCKS];
   int page_full;                   /* and the copied page */
   uint16_t page_mask[UI_MASKS];
   uint8_t page_pitch[UI_PAGE], page_chord[UI_PAGE][UI_CHORD];
   int8_t page_lock[UI_PAGE][UI_LOCKS];
   int pat_full;                    /* and the copied pattern, as a state holds one */
   uint8_t pat_clip[UI_PAT_BYTES];
   /* an LFO's pin on its way to a knob, main thread only: what is heard meanwhile is not saved */
   int pin;                         /* the LFO, or -1 */
   int pin_kit[2];                  /* PAGE and DEST as it was, */
   uint64_t pin_steps;              /* or the locks of these steps, held when it was taken, */
   int pin_pat;                     /* in this pattern */
   int8_t pin_lock[UI_STEPS][2];
} MtUi;

/* Implemented by the plug-in, called on the main thread. */
void mt_ui_begin(const clap_plugin_t *p, int id);
void mt_ui_set(const clap_plugin_t *p, int id, double value);   /* outside begin/end it is one whole gesture */
void mt_ui_end(const clap_plugin_t *p, int id);
void mt_ui_try(const clap_plugin_t *p, int id, double value);   /* sounds at once, but the host does not know: no gesture, no automation */
void mt_ui_tried(const clap_plugin_t *p);                       /* what was tried stays: the host reads the values again */
void mt_ui_pattern_changed(const clap_plugin_t *p, const char *what);   /* one undo step, named, unless a change is open */
void mt_ui_change_begin(const clap_plugin_t *p);   /* the edits until mt_ui_change_end are one undo step */
void mt_ui_change_end(const clap_plugin_t *p);
void mt_ui_rec(const clap_plugin_t *p, bool on);   /* off ends the pass: one undo step */
void mt_ui_rec_turn(const clap_plugin_t *p, int id, double value);   /* sounds, and locks the nearest step */
void mt_ui_rec_hold(const clap_plugin_t *p, int id, double value);   /* locks every step the playhead comes to, until id -1 */
bool mt_ui_resize(const clap_plugin_t *p, int percent);   /* asks the host for the editor at this size; false if it won't */
void mt_ui_resized(const clap_plugin_t *p);   /* the editor's new size has settled: the host should save it */
bool mt_ui_keys_off(const clap_plugin_t *p);   /* KEYBOARD CAPTURE starts off in this instance's editor */
void mt_ui_keep_keys(const clap_plugin_t *p, bool on);   /* DEFAULT: it starts so from now on; the host should save it */
bool mt_ui_close_by_window(const clap_plugin_t *p);   /* this host notices only its window's own close button */
bool mt_ui_close(const clap_plugin_t *p);   /* asks the host to close the editor, which it may do at once; false if it won't */
void mt_ui_cycle(const clap_plugin_t *p, int spd, int mult, char *out, uint32_t cap);   /* an LFO's cycle as a note value that fits a tab; hidden: "" */
bool mt_ui_cycle_from(const clap_plugin_t *p, const char *text, int mult_now, int *spd, int *mult);   /* the SPD and MULT nearest to a typed one */
bool mt_ui_precise(const clap_plugin_t *p, int id);   /* the knob reads in real units too, in brackets */
int mt_ui_beside(const clap_plugin_t *p, int id);     /* the parameter that such a text also comes from, or -1 */
void mt_ui_text(const clap_plugin_t *p, int id, double v, double by, char *out, uint32_t cap);    /* as value_to_text; by: that parameter's value */
bool mt_ui_value(const clap_plugin_t *p, int id, const char *text, double by, double *v);         /* as text_to_value */
bool mt_ui_pattern_has(const clap_plugin_t *p, int k);   /* it has a trig, a lock, a length other than 16 or a speed other than 1X */
void mt_ui_copy_pattern(const clap_plugin_t *p, int k);
void mt_ui_paste_pattern(const clap_plugin_t *p, int k);   /* replaces all of it: one undo step */
bool mt_ui_precise_hidden(void);          /* a setting, every instance's: no text in brackets but the unit's own */
void mt_ui_hide_precise(bool hide);       /* and every instance's host reads its texts again */
void mt_ui_set_length(const clap_plugin_t *p, int length);   /* fills pages it reaches, as the unit does */
bool mt_ui_page_empty(const clap_plugin_t *p, int page);   /* no trig and no lock on it, past the length too */
void mt_ui_copy_page(const clap_plugin_t *p, int page);
void mt_ui_paste_page(const clap_plugin_t *p, int page, bool locks_only);   /* locks_only: the trigs stay */
int mt_ui_bipolar(const clap_plugin_t *p, int id);
int mt_ui_unused(const clap_plugin_t *p, int id);
int mt_ui_machine(const clap_plugin_t *p);   /* MT_SIN.. of mono_track.h */
const char *mt_ui_machine_name(int machine);   /* "SWAVE SAW"; NULL past the last */
/* Mono Track SUPER: an editor is one track's. */
int mt_ui_track(const clap_plugin_t *p);                   /* which, 0-5; -1 for a plug-in of one track */
void mt_ui_show_track(const clap_plugin_t *p, int track);  /* asks for that track's editor in this one's place: this one is destroyed soon after */
void mt_ui_set_machine(const clap_plugin_t *p, int machine);   /* the track takes it; its editor is made anew */
#define MT_UI_SYSEX 16384   /* room for a kit's or a pattern's dump */
int mt_ui_sysex_import(const clap_plugin_t *p, const uint8_t *bytes, size_t n);   /* a .syx file's kits and patterns into the unit's memory; how many were taken. One kit alone is loaded too; the editor is made anew soon after */
uint64_t mt_ui_track_mask(const clap_plugin_t *p, int which);   /* the shown pattern's slide (0) or swing (1) track of this track, a bit a step; 0 for a plug-in of one track */
void mt_ui_track_toggle(const clap_plugin_t *p, int which, int step);   /* a step of it switched: an undo step */
int mt_ui_kit(const clap_plugin_t *p);                 /* the number of the kit being played, 0-127; -1 for a plug-in of one track */
bool mt_ui_kit_load(const clap_plugin_t *p, int n);    /* kit n of the memory is played; false if nothing was put there. The editor is made anew soon after */
bool mt_ui_kit_save(const clap_plugin_t *p, int n);    /* the kit being played is saved as kit n */
int mt_ui_sysex_pattern(const clap_plugin_t *p, uint8_t *out);   /* the pattern playing as its dump (MT_UI_SYSEX bytes at most); 0 for a plug-in of one track */
int mt_ui_sysex_kit(const clap_plugin_t *p, uint8_t *out);   /* the kit being played, saved in the memory, as its dump (MT_UI_SYSEX bytes at most); 0 for a plug-in of one track */

/* The editor (mono_track_gui.m). */
enum { MT_GUI_W = 1368, MT_GUI_H = 432 };   /* 388 before 0.23.0, when the trig lanes came above the pads */
void mt_gui_read_settings(void);
uint32_t mt_gui_default_width(void);   /* what the user set for new instances, or MT_GUI_W; reads the settings file */
void *mt_gui_create(const clap_plugin_t *p, MtUi *ui);
void mt_gui_destroy(void *gui);
void mt_gui_set_parent(void *gui, void *ns_view);
void mt_gui_set_size(void *gui, uint32_t w, uint32_t h);
int mt_gui_dragged(void *gui, bool w, bool h);   /* adjust_size asks with another width, height: the sides that this drag of the window has moved (1 width, 2 height); 0: no drag */
void mt_gui_resized(void *gui);   /* the host gave it a new size */
void mt_gui_loaded(void *gui);   /* a state was loaded under it */
void mt_gui_show(void *gui);
void mt_gui_hide(void *gui);

#endif
