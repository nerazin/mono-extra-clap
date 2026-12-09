/* mono_six_host.h - the main CPU's part that lies between a Monomachine's
 * tracks: where a note goes.
 *
 * A port of OS 1.32B's note handler (0x24c3fa) as far as it is about the six
 * tracks together:
 *   - the channels: a track's own (base..base+5), MULTI TRIG's, AUTO TRACK's;
 *   - MULTI TRIG in its modes ALL TRK and SPLIT KEY (0x244864, 0x2447c8,
 *     0x2446b4, 0x24702c), with MULTI ENV's commands for the DSPs' word 33;
 *   - TRIG POS, a track's notes passed on to others (table 0x2bffb2, built by
 *     the setter 0x243232), for notes from outside and from the sequencer;
 *   - the count of each held note (0x29c0bc): a note sounds until its last
 *     note-off, and a note-on for one still held lets it go first.
 * m6_note gives the note-ons and releases as the handler hands them to a
 * track's note-on 0x246060 and release 0x24b6f6. Those two are here as
 * m6_voice_on and m6_voice_off: the track's list of held notes, and KIT >
 * TRIG's PORTAMENTO and LEGATO TRIG MODES (setters 0x24300a, 0x24309a,
 * 0x243122, 0x2431aa).
 * In POLY the poly track's notes pass through to its voice allocator.
 * TRANSPOSE is here too: what moves each track's notes, and its scales.
 * The arpeggiators are here too (not the MIDI tracks'). In POLY they take
 * the keys and the sequencer's notes as ever, and the poly track's own plays
 * into the voice allocator.
 * Not here yet: recording, the MIDI tracks, the song's transposes, MULTI MAP
 * and the SEQ modes of MULTI TRIG.
 * C99. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_SIX_HOST_H
#define MONO_SIX_HOST_H

#include <stdint.h>
#include <string.h>

enum { M6_TRACKS = 6, M6_OUT = 128 };
enum { M6_SRC_MIDI = 0, M6_SRC_SEQ = 1, M6_SRC_ARP = 2, M6_SRC_POS = 3, M6_SRC_AUTO = 8 };   /* the handler's second argument */
enum { M6_ALL_TRK, M6_SPLIT_KEY };

/* What the handler does to a track. on 1: the note-on 0x246060(track, key, vel); 0: the release 0x24b6f6(track, key);
 * M6_CUT: the track's trig cell set to 2, the AMP envelope's release with the held keys left as they are (a mute).
 * key: the note the track plays, after TRANSPOSE; raw: the note as it came (in POLY key is raw too: the allocator is
 * given the note as it came, and each voice transposes).
 * r, back: what m6_voice_on or m6_voice_off made of it; M6_LATER in POLY, where the allocator picks the voice first. */
enum { M6_CUT = 2, M6_PITCH = 3, M6_TRIGS = 4, M6_LATER = 0xff };   /* M6_PITCH: key is the track's pitch alone; M6_TRIGS: key is the trigs to set, AMP 1, FILT 2, LFO 4 */
typedef struct { uint8_t on, track, key, vel, src, r; int8_t back; uint8_t raw; } M6Msg;

/* A track's arpeggiator in a pattern (the pattern's bytes +0x44c PLAY and OJMP, +0x452 MODE, +0x458 RNGE, +0x45e SPD,
 * +0x464 the trig switches, +0x46a the rhythm track's length, +0x470 the track itself). RNGE and SPD are kept one less
 * than shown: 0 is one octave, 5 a step every six MIDI clocks. */
enum { M6_ARP_OFF, M6_ARP_KEY, M6_ARP_SID, M6_ARP_ADD };
enum { M6_PLAY_TRUE, M6_PLAY_UP, M6_PLAY_DOWN, M6_PLAY_CYCLE, M6_PLAY_RND };
typedef struct {
   int8_t play;        /* PLAY in the low three bits, OJMP above them */
   int8_t mode, range, speed, trigs, length;
   int8_t step[16];    /* the rhythm and offset track: -1 a rest, else the offset + 64 */
} M6ArpSet;
typedef struct {
   int pos, count, keys;        /* 0x2bbc60 the place in the list, 0x2bbc78 the notes in it, 0x2bbc90 the keys down */
   int div, dir, at, oct;       /* 0x2bbca8 clocks counted, 0x2bbcc0 CYCLE's way, 0x2bbce0 the rhythm track's place, 0x2bbcf8 the octave */
   int first;                   /* 0x2bbd10: the next note is the first, which trigs all */
   int mode, trigs, from;       /* 0x2c0dba, 0x2bbd28, 0x2bbfd0: the MODE and trig switches in use, the pattern the clock reads */
   int waiting;                 /* 0x2c0d8a: settings changed, taken at the next note into the list */
   int sounding;                /* 0x26d020 */
   int8_t last;                 /* 0x2bc25b: the note sounding */
   int8_t sorted[32], played[32];   /* 0x2bbae0, 0x2bbba0 */
} M6Arp;

typedef struct {
   /* settings: channels 0-15, -1 none */
   int base, multi_ch, auto_ch;
   int auto_first;          /* the plug-in's: AUTO TRACK before a track's own channel (the unit asks the other way round) */
   int mode, split_key, split_track;
   int shown;               /* the track selected (0x224800) */
   int poly, poly_track;    /* POLY (0x2bff12, 0x2bff16): the poly track's notes go to its own voices, the others' nowhere */
   int arp_seq;             /* POLY (0x29bd00): the last note into an arpeggiator came from the sequencer, not from a key */
   /* CONTROL OUT1 as the arpeggiators' clock reads it: its notes to the track (0x2c02f6), to MIDI out (0x2c02fa) for the
      tracks that have a channel (0x2c02c6), and the sequencer's to the track (0x2c02ee), which gates the note-off when an
      arpeggiator's list is empty or its settings are taken. What goes out waits in midi[] for the wrapper. */
   int arp_int, arp_out, seq_int, seq_out, span;   /* seq_out: 0x2c02f2, the sequencer's notes to MIDI out */
   struct { uint8_t track, key, vel, nrpn; } midi[32];   /* nrpn: key is the NRPN's number and vel its value, on the base channel */
   int midi_n;
   int mute[M6_TRACKS];     /* 0x2bfeaa: 0 open, 2 just muted, 1 muted and MULTI TRIG's note-offs have emptied its list */
   /* TRIG POS */
   int8_t pos[M6_TRACKS];             /* the kit's bytes (0x7002d5): the track a track's notes go on to, -1 none */
   uint8_t pos_on[M6_TRACKS];         /* 0x2bff9a */
   int8_t to[M6_TRACKS][12];          /* 0x2bffb2: 1 where the chain reaches, -1 elsewhere; 6-11 are the MIDI tracks */
   /* 0x29cdeb: a note passed on to a track and not let go, at 0x7f x track + note: the OS steps 0x7f a track, so a track's
      note 127 is the next one's note 0. Right behind them (0x29d0e5) it counts the notes passed on to each track, so track
      6's note 127 is also track 1's count: once a note was passed on to track 1, note 127 is not passed on to track 6. */
   uint8_t sent[(M6_TRACKS - 1) * 0x7f + 127 + M6_TRACKS];
   /* notes */
   int held[M6_TRACKS][128];          /* 0x29c0bc */
   int keys[M6_TRACKS];               /* 0x2c02aa: keys down from outside */
   int multi_held;                    /* 0x2c0166 */
   int8_t auto_key[128], auto_ch_of[128];   /* 0x2bf896, 0x2c1b60: where an AUTO TRACK note-on went, for its note-off */
   int env;                           /* MULTI ENV's command for the next frame, tracks 1-3's DSP (0x10009ac): 1 attack, 2 release */
   int env_a;                         /* and tracks 4-6's (0x1000a0c): MULTI TRIG sets both, an arpeggiator's first note its own */
   uint8_t *seq_held[M6_TRACKS];      /* the notes each track's sequencer holds (0x2ab51c) and how many (0x26d008): the tracks' own */
   int *seq_n[M6_TRACKS];
   /* a track's held notes, a list from the oldest to the newest */
   int count[M6_TRACKS];              /* 0x2c010e */
   int8_t top[M6_TRACKS];             /* 0x2bf890: the newest, the one sounding; -1 none */
   uint8_t in[M6_TRACKS][128];        /* 0x2bf916 */
   /* 0x2c0e52: the oldest of each track, then (0x2c0e58) each note's note under it. With no note held the OS reads and
      writes at index -1: track 1's is track 6's oldest, another track's the note 127 of the track before. */
   int8_t low[M6_TRACKS + M6_TRACKS * 128];
   /* 0x2c165d: each note's note above it, the newest's the oldest. One byte early here, for index -1 of track 1 (in the
      OS the last byte of the AUTO TRACK notes' sources, 0x2c15dd, which only the MIDI tracks read). */
   int8_t high[1 + M6_TRACKS * 128];
   /* KIT > TRIG */
   int port_always[M6_TRACKS];        /* 0x2bff22: PORTAMENTO ALWAYS, else ONLY LEGATO */
   int legato[3][M6_TRACKS];          /* 0x2bff52, 0x2bff6a, 0x2bff82: LEGATO TRIG MODES AMP, FILT, LFO */
   int some_off[M6_TRACKS];           /* 0x2bff3a: one of the three was turned off */
   int no_port[M6_TRACKS];            /* 0x1001868: the frame routine sends PORT as 0, and ends the flag at its next slew */
   /* TRANSPOSE: the pattern's settings (its bytes 0x427 PAT, 0x428 TRACK x 6, 0x42e SCALE x 6, 0x434 KEY x 6) and the song's */
   int8_t tr_pat, tr_track[M6_TRACKS], tr_scale[M6_TRACKS], tr_key[M6_TRACKS];
   int tr_song, tr_song_track[M6_TRACKS];   /* 0x2bdf06, 0x2bdf0a */
   int tr[M6_TRACKS], scale[M6_TRACKS];     /* 0x2c0d12, 0x2c0d2a: what moves a track's notes; scale -1 none, -2 FIX, else 12 or 21 less the key */
   int seq_tr[M6_TRACKS];                   /* 0x2bd9fa: a played sequence's transpose, which the sequencer's notes give word 34 */
   int32_t trn[M6_TRACKS];                  /* word 34: the second glide's target */
   int tr_wait[M6_TRACKS];                  /* 0x2c0d72: a change waits for the track's last key to go */
   /* the arpeggiators */
   int pattern;                             /* the pattern playing (0x2bda2e), 0..127 */
   M6ArpSet arp_set[128][M6_TRACKS];        /* each pattern's settings */
   M6Arp arp[M6_TRACKS];
   uint32_t rnd_a, rnd_b;                   /* RND's two words, shared by the tracks (0x2bbcd8, 0x2bbcdc) */
} MonoSixHost;

static void m6_host_reset(MonoSixHost *c) {
   memset(c, 0, sizeof *c);
   c->arp_int = c->seq_int = 1;
   c->span = M6_TRACKS;
   c->multi_ch = c->auto_ch = -1;
   c->split_key = 60;
   c->split_track = 3;
   memset(c->pos, -1, sizeof c->pos);
   memset(c->to, -1, sizeof c->to);
   memset(c->auto_key, -1, sizeof c->auto_key);
   memset(c->top, -1, sizeof c->top);   /* as the OS starts (0x24ef86) */
   memset(c->low, -1, sizeof c->low);
   memset(c->high, -1, sizeof c->high);
   for (int t = 0; t < M6_TRACKS; ++t) c->port_always[t] = c->legato[0][t] = c->legato[1][t] = c->legato[2][t] = 1;   /* a new kit's (0x24333a) */
   memset(c->scale, -1, sizeof c->scale);
   for (int k = 0; k < 128; ++k)
      for (int t = 0; t < M6_TRACKS; ++t) {   /* a cleared pattern's (0x22d208): off, 16ths (six clocks), one octave, all trigs, eight steps with no offset */
         c->arp_set[k][t] = (M6ArpSet){0, M6_ARP_OFF, 0, 5, 7, 8, {0}};
         memset(c->arp_set[k][t].step, 64, sizeof c->arp_set[k][t].step);
      }
   for (int t = 0; t < M6_TRACKS; ++t) c->arp[t].dir = 1;
   c->rnd_a = 0x12d3d16;
   c->rnd_b = 0x27b35ea9;
}

/* ---- TRANSPOSE ---------------------------------------------------------------------
 * What moves a track's notes (0x22f07e): the track's and the song track's transpose, and unless SCALE is FIX the
 * pattern's and the song's too. In POLY every voice has the poly track's. */
enum { M6_SCALE_OFF, M6_SCALE_FIX, M6_SCALE_MAJ, M6_SCALE_MIN };
static void m6_transpose_now(MonoSixHost *c, int t) {
   const int from = c->poly ? c->poly_track : t, mode = c->tr_scale[from];
   c->tr[t] = c->tr_song_track[from] + c->tr_track[from];
   if (mode == M6_SCALE_FIX) { c->scale[t] = -2; return; }
   c->tr[t] += c->tr_song + c->tr_pat;
   if (mode == M6_SCALE_OFF) c->scale[t] = -1;
   else if (mode == M6_SCALE_MAJ) c->scale[t] = 12 - c->tr_key[from];
   else if (mode == M6_SCALE_MIN) c->scale[t] = 21 - c->tr_key[from];
}
/* A transpose setting of track t changed, or its pattern (0x22f3ae): taken at once with no key held on the track, else
 * when its last key goes, so a held note's release finds the note it began as. */
static void m6_transpose(MonoSixHost *c, int t) {
   if (c->count[t]) { c->tr_wait[t] = 1; return; }
   c->tr_wait[t] = 0;
   m6_transpose_now(c, t);
}
/* A note as track t plays it: moved, and in MAJ or MIN a note off the key's scale a semitone down. -1: it left 0..127
 * and is dropped. (Below its table's start the OS reads what lies before it; all of that leaves the note out of range.) */
static int m6_moved(const MonoSixHost *c, int t, int key) {
   int n = key + c->tr[t];
   if (c->scale[t] >= 0) {
      if (n + c->scale[t] < 0) return -1;
      n -= 0x54a >> (n + c->scale[t]) % 12 & 1;   /* the five black keys of C major (0x257e64) */
   }
   return n < 0 || n > 127 ? -1 : n;
}

/* ---- a track's held notes, and KIT > TRIG -----------------------------------------
 * PORTAMENTO (0x24300a). ONLY LEGATO works through a flag that makes the frame routine send PORT as 0 until its next
 * slew, from where PORT comes back (mt_host_begin in mono_track_host.h). The flag is set here when no note is held,
 * and by a note-on with none held: that note does not glide, the notes played over it do, once PORT is back. */
static void m6_portamento(MonoSixHost *c, int t, int always) {
   c->port_always[t] = always;
   c->no_port[t] = always ? 0 : c->count[t] == 0;
}
/* LEGATO TRIG MODES (0x24309a AMP, 0x243122 FILT, 0x2431aa LFO; which: 0-2). */
static void m6_legato(MonoSixHost *c, int t, int which, int on) {
   if (!on) c->some_off[t] = 1;
   else if (c->legato[(which + 1) % 3][t] && c->legato[(which + 2) % 3][t]) c->some_off[t] = 0;
   c->legato[which][t] = on;
}

enum { M6_AMP = 1, M6_FILT = 2, M6_LFO = 4, M6_NOTE = 8, M6_RELEASE = 16 };
/* A track's note-on (0x246060). 0: the note is in the list already, nothing happens. Else M6_NOTE, the pitch, KIT
 * ASSIGN's KEY and VEL being this note's, with the trigs it gives: all three, or with a note held already and one of
 * the LEGATO TRIG MODES off those that are on. The OS writes all three trig cells: a trig it does not give takes back
 * one still waiting for the frame. */
static int m6_voice_on(MonoSixHost *c, int t, int note) {
   if (c->in[t][note]) return 0;
   const int n = c->count[t]++, top = c->top[t];
   int8_t *bottom = &c->low[t], *prev = c->low + M6_TRACKS + 128 * t, *next = c->high + 1 + 128 * t;
   if (n == 0) {
      if (!c->port_always[t]) c->no_port[t] = 1;
      *bottom = (int8_t)note;
      next[top] = (int8_t)note;
      next[note] = (int8_t)note;
   } else {
      next[top] = (int8_t)note;
      next[note] = *bottom;
   }
   prev[note] = (int8_t)top;
   c->in[t][note] = 1;
   c->top[t] = (int8_t)note;
   if (n < 1 || !c->some_off[t]) return M6_NOTE | M6_AMP | M6_FILT | M6_LFO;
   return M6_NOTE | (c->legato[0][t] ? M6_AMP : 0) | (c->legato[1][t] ? M6_FILT : 0) | (c->legato[2][t] ? M6_LFO : 0);
}
/* A track's release (0x24b6f6). 0: nothing to hear (the note was not in the list, or not the one sounding).
 * M6_RELEASE: the last note went, the AMP envelope's release. M6_NOTE: the note sounding went and the one under it
 * sounds on, *back: the pitch and KIT ASSIGN's KEY are its, with no trig. */
static int m6_voice_off(MonoSixHost *c, int t, int note, int *back) {
   if (!c->in[t][note]) return 0;
   c->in[t][note] = 0;
   const int n = c->count[t];
   int8_t *bottom = &c->low[t], *prev = c->low + M6_TRACKS + 128 * t, *next = c->high + 1 + 128 * t;
   if (n == 1) {
      *bottom = c->top[t] = -1;
      c->count[t] = 0;
      if (c->tr_wait[t]) { c->tr_wait[t] = 0; m6_transpose_now(c, t); }
      return M6_RELEASE;
   }
   c->count[t] = n - 1;
   if (c->top[t] == note) { *back = c->top[t] = prev[note]; return M6_NOTE; }
   if (*bottom != note) { const int under = prev[note]; next[under] = next[note]; prev[next[note]] = (int8_t)under; }
   else *bottom = next[note];
   return 0;
}

/* TRIG POS's setter (0x243232). A track that points at itself points nowhere.
 * Every track that passes notes on gets its row again: the chain from its own
 * byte through the others', up to six links, without itself. A row is built
 * only when some track is given a target, so one taken away leaves the chains
 * through it as they were until then. */
static void m6_trig_pos(MonoSixHost *c, int t, int target) {
   if (target == t) target = -1;
   c->pos[t] = (int8_t)target;
   if (target == -1) { c->pos_on[t] = 0; return; }
   c->pos_on[t] = 1;
   for (int k = 0; k < M6_TRACKS; ++k) {
      if (!c->pos_on[k]) continue;
      memset(c->to[k], -1, sizeof c->to[k]);
      int i = c->pos[k];
      if (i == -1) continue;
      for (int n = 0; n < 6; ++n) {
         c->to[k][i] = 1;
         i = c->pos[i];
         if (i > 5 || i == -1) break;
      }
      c->to[k][k] = -1;
   }
}

static int m6_note(MonoSixHost *c, int ch, int key, int vel, int src, M6Msg *out, int n);

/* Every note a track's sequencer still holds gets its note-off. */
static int m6_seq_off(MonoSixHost *c, int t, M6Msg *out, int n) {
   while (c->seq_n[t] && *c->seq_n[t]) {
      const int key = c->seq_held[t][--*c->seq_n[t]];
      if (c->seq_int) n = m6_note(c, c->base + t, key, 0, M6_SRC_SEQ, out, n);
      /* and to MIDI out, as the sequencer's own note-offs go (not while the track's arpeggiator plays them out) */
      if (c->seq_out && t < c->span && !(c->arp_out && c->arp[t].mode) && c->midi_n < 32) { c->midi[c->midi_n].track = (uint8_t)t; c->midi[c->midi_n].key = (uint8_t)key; c->midi[c->midi_n].vel = 0; c->midi[c->midi_n++].nrpn = 0; }
   }
   return n;
}

static int m6_put(MonoSixHost *c, M6Msg *out, int n, int on, int t, int key, int vel, int src, int raw) {
   int back = -1;
   const int r = on >= M6_CUT ? 0 : c->poly ? M6_LATER : on ? m6_voice_on(c, t, key) : m6_voice_off(c, t, key, &back);
   if (n < M6_OUT) out[n] = (M6Msg){(uint8_t)on, (uint8_t)t, (uint8_t)key, (uint8_t)vel, (uint8_t)src, (uint8_t)r, (int8_t)back, (uint8_t)raw};
   return n + 1;
}

/* ---- the arpeggiator --------------------------------------------------------------
 * The state as a stop leaves it (0x22fa14). It seeds RND, which all tracks share. */
static void m6_arp_reset(MonoSixHost *c, int t) {
   M6Arp *a = &c->arp[t];
   a->pos = a->count = a->keys = a->div = a->at = a->oct = a->first = 0;
   a->dir = 1;
   c->rnd_a = 0x12d3d16;
   c->rnd_b = 0x27b35ea9;
}
/* An arpeggiator's own note, on or off, as its clock sends it (0x232386): to the track through the handler if that is on
 * (internal), and to MIDI out if CONTROL OUT1's ARP has OUT and the track has a channel. */
static int m6_arp_send(MonoSixHost *c, int t, int key, int vel, int internal, M6Msg *out, int n) {
   if (c->arp_out && t < c->span && c->midi_n < 32) { c->midi[c->midi_n].track = (uint8_t)t; c->midi[c->midi_n].key = (uint8_t)key; c->midi[c->midi_n].vel = (uint8_t)vel; c->midi[c->midi_n++].nrpn = 0; }
   return internal ? m6_note(c, c->base + t, key, vel, M6_SRC_ARP, out, n) : n;
}
/* Its note sounding ends: before its next note (own), by the ARP setting; with its list empty or its settings taken, by
 * the SEQUENCER's (the OS reads 0x2c02ee there). */
static int m6_arp_quiet_by(MonoSixHost *c, int t, int own, M6Msg *out, int n) {
   M6Arp *a = &c->arp[t];
   if (!a->sounding) return n;
   a->sounding = 0;
   return m6_arp_send(c, t, a->last, 0, own ? c->arp_int : c->seq_int, out, n);
}
static int m6_arp_quiet(MonoSixHost *c, int t, M6Msg *out, int n) { return m6_arp_quiet_by(c, t, 0, out, n); }
/* The pattern's settings are taken (0x232b04): the MODE and trig switches in use, the pattern the clock reads, all else
 * as after a stop. */
static int m6_arp_take(MonoSixHost *c, int t, M6Msg *out, int n) {
   n = m6_arp_quiet(c, t, out, n);
   c->arp[t].mode = c->arp_set[c->pattern][t].mode;
   c->arp[t].trigs = c->arp_set[c->pattern][t].trigs;
   c->arp[t].from = c->pattern;
   m6_arp_reset(c, t);
   return n;
}
/* A setting of the track's arpeggiator changed, or the pattern (0x232ef6): with MODE at OFF taken at once, else at the
 * next note into the list. */
static int m6_arp_changed(MonoSixHost *c, int t, M6Msg *out, int n) {
   c->arp[t].waiting = c->arp_set[c->pattern][t].mode != M6_ARP_OFF;
   return c->arp[t].waiting ? n : m6_arp_take(c, t, out, n);
}
/* The arpeggiator window's setter (0x232f54): each setting that is in range goes into the pattern. The trig switches
 * are in use at once. A MODE other than the one in use: taken as m6_arp_changed takes it when either of the two is OFF,
 * else at once. The rest the clock reads from the pattern as it stands. */
static int m6_arp_settings(MonoSixHost *c, int t, const M6ArpSet *v, M6Msg *out, int n) {
   M6ArpSet *s = &c->arp_set[c->pattern][t];
   M6Arp *a = &c->arp[t];
   if ((v->play & 7) <= M6_PLAY_RND) s->play = v->play;
   if (v->trigs != s->trigs) a->trigs = s->trigs = v->trigs;
   if (v->mode >= 0 && v->mode <= M6_ARP_ADD) {
      s->mode = v->mode;
      if (v->mode != a->mode) n = !a->mode || !v->mode ? m6_arp_changed(c, t, out, n) : m6_arp_take(c, t, out, n);
   }
   if (v->range >= 0 && v->range <= 8) s->range = v->range;
   if (v->speed >= 0 && v->speed <= 95) s->speed = v->speed;
   if (v->length >= 1 && v->length <= 16) s->length = v->length;
   memcpy(s->step, v->step, sizeof s->step);
   return n;
}
/* A note into the list: a key's (0x232bda) or the sequencer's (0x232d68, seq), which differ in whether a note sorted in
 * at the list's place moves the place on. But in ADD the list is first cut to the keys down: in KEY that changes
 * nothing, in SID a key after all were let go begins a new list. The first note sounds at the next clock.
 * shortcut: the OS has room for 32 notes a track and with more keys down than that writes into the next track's list;
 * here the 33rd on is not taken. */
static int m6_arp_on(MonoSixHost *c, int t, int note, int seq, M6Msg *out, int n) {
   M6Arp *a = &c->arp[t];
   const M6ArpSet *now = &c->arp_set[c->pattern][t];
   if (a->waiting) { n = m6_arp_take(c, t, out, n); a->waiting = 0; }
   if (a->count < 31) {
      if (now->mode != M6_ARP_ADD) a->count = a->keys > 31 ? 31 : a->keys;
      const int k = a->count;
      a->played[k] = (int8_t)note;
      if (k) {
         int i = 0;
         while (i < k && a->sorted[i] <= note) ++i;
         if (i < k) {
            if (now->play && (seq ? i < a->pos : i <= a->pos)) ++a->pos;
            memmove(a->sorted + i + 1, a->sorted + i, (size_t)(k - i));
         }
         a->sorted[i] = (int8_t)note;
         ++a->count;
      } else {
         a->sorted[0] = (int8_t)note;
         a->count = 1;
         a->pos = 0;
         a->oct = -1;
         a->at = 0;
      }
      if (a->count == 1) { a->first = 1; a->div = now->speed; }
   }
   ++a->keys;
   return n;
}
/* A note out of the list (0x22fcac), by the MODE in use. KEY: it leaves the list. SID: the list stays and goes on
 * playing when the last key goes, unless it held one note. ADD: the list empties when the last key goes. With the keys
 * gone the AMP envelope is released, unless all three trig switches are on (then the notes' own note-offs do it). */
static int m6_arp_off(MonoSixHost *c, int t, int note, M6Msg *out, int n) {
   M6Arp *a = &c->arp[t];
   if (a->mode == M6_ARP_SID) {
      if (--a->keys > 0) return n;
      a->keys = 0;
      if (a->count == 1) { a->count = 0; return m6_put(c, out, n, M6_CUT, t, 0, 0, M6_SRC_ARP, 0); }
   } else if (a->mode == M6_ARP_ADD) {
      if (--a->keys > 0) return n;
      a->keys = a->count = 0;
   } else {
      const int k = a->count;
      for (int i = 0; i < k; ++i)
         if (a->sorted[i] == note) {
            if (c->arp_set[a->from][t].play && i < a->pos) --a->pos;
            memmove(a->sorted + i, a->sorted + i + 1, (size_t)(k - 1 - i));
         }
      for (int i = 0; i < k; ++i)
         if (a->played[i] == note) {
            memmove(a->played + i, a->played + i + 1, (size_t)(k - 1 - i));
            if (a->count > 0) { --a->count; --a->keys; }
         }
      if (a->keys > 0) return n;
      a->keys = a->count = 0;
   }
   return a->trigs == 7 ? n : m6_put(c, out, n, M6_CUT, t, 0, 0, M6_SRC_ARP, 0);
}
/* The octave moves on, back to the first after RNGE of them. */
static void m6_arp_octave(M6Arp *a, const M6ArpSet *s) { if (a->oct++ >= s->range) a->oct = 0; }
/* One MIDI clock of track t's arpeggiator (0x232386): every SPD + 1 clocks a step of the rhythm track, which if it is
 * no rest plays the list's next note by PLAY, RNGE and OJMP, moved by the step's offset. With all three trig switches
 * on that is a note-off and a note-on through the handler; else the pitch alone and the trigs that are on. The first
 * note of a list trigs all, and writes 3 where MULTI ENV's command is kept for the track's DSP if the track is its
 * first: on tracks 1 and 4 an arpeggiator's first note opens MULTI ENV. */
static int m6_arp_clock(MonoSixHost *c, int t, M6Msg *out, int n) {
   M6Arp *a = &c->arp[t];
   const M6ArpSet *s = &c->arp_set[a->from][t];
   if (a->count == 1 && !a->first && a->mode == M6_ARP_SID) {   /* SID with one note does not play */
      if (a->div++ >= s->speed) a->div = s->speed;
      return n;
   }
   if (a->div++ < s->speed) return n;
   a->div = 0;
   if (a->count < 1 || (a->waiting && (a->trigs & 1))) return m6_arp_quiet(c, t, out, n);
   const int step = s->step[a->at & 15], count = a->count, play = s->play & 7, jump = s->play >> 3;
   if (++a->at >= s->length) a->at = 0;
   if (step == -1) return n;
   if (play <= M6_PLAY_UP) {
      const int turn = count - jump < 1 ? 1 : count - jump;
      if (turn == a->pos) m6_arp_octave(a, s);
      if (a->pos >= count) a->pos = 0;
   } else if (play == M6_PLAY_DOWN) {
      if (count == 1) { a->pos = 0; m6_arp_octave(a, s); }
      else {
         --a->pos;
         if ((jump - 1 < count - 2 ? jump - 1 : count - 2) == a->pos) m6_arp_octave(a, s);
         if (a->pos < 0) a->pos = count - 1;
      }
   } else if (play == M6_PLAY_CYCLE) {
      if (count == 1) { a->pos = 0; m6_arp_octave(a, s); }
      else {
         int x;
         if (a->pos < 0) { a->pos = 1; a->dir = 1; x = 2 * count - a->pos - 2; }
         else if (a->pos < count) x = a->dir == 1 ? 2 * count - a->pos - 2 : a->pos;
         else { a->pos = count - 2; a->dir = -1; x = a->pos; }
         if ((jump < 2 * count - 3 ? jump : 2 * count - 3) == x) m6_arp_octave(a, s);
      }
   } else if (play == M6_PLAY_RND) {
      const uint32_t x = c->rnd_a + c->rnd_b;
      a->pos = (int)((x >> 8) % (uint32_t)count);
      c->rnd_b = c->rnd_a;
      c->rnd_a = x;
      if (!a->pos) m6_arp_octave(a, s);
   }
   const int from = (play == M6_PLAY_TRUE ? a->played : a->sorted)[a->pos & 31];
   if (a->oct < 0) ++a->oct;
   const int note = (int8_t)(step + (int8_t)a->oct * 12 - 64 + from);
   n = m6_arp_quiet_by(c, t, 1, out, n);
   int trigs = a->trigs;
   if (a->first) {
      a->first = 0;
      trigs = 7;
      if (t == 0) c->env = 3; else if (t == 3) c->env_a = 3;
   }
   if (a->trigs == 7) {
      a->last = (int8_t)note;
      ++a->sounding;
      n = m6_arp_send(c, t, note, 100, c->arp_int, out, n);
   } else {   /* a trig switch off: the pitch alone and the trigs that are on, as NRPNs 0x70 + track and 0x7f; out too */
      const int pitch = m6_moved(c, t, note), nrpn[2][2] = {{0x70 + t, note & 127}, {0x7f, 8 * t + trigs}};
      for (int i = 0; i < (trigs ? 2 : 1); ++i)
         if (c->arp_out && c->span > 0 && c->midi_n < 32) { c->midi[c->midi_n].track = (uint8_t)t; c->midi[c->midi_n].key = (uint8_t)nrpn[i][0]; c->midi[c->midi_n].vel = (uint8_t)nrpn[i][1]; c->midi[c->midi_n++].nrpn = 1; }
      if (c->arp_int && pitch >= 0) n = m6_put(c, out, n, M6_PITCH, t, pitch, 0, M6_SRC_ARP, note);
      if (c->arp_int && trigs) n = m6_put(c, out, n, M6_TRIGS, t, trigs, 0, M6_SRC_ARP, 0);
   }
   if (play <= M6_PLAY_UP) ++a->pos;
   else if (play == M6_PLAY_CYCLE) a->pos += a->dir;
   return n;
}

/* A note for track t. From outside (MIDI, AUTO TRACK, MULTI TRIG) it is passed
 * on by TRIG POS at once; from the sequencer only to tracks that are not
 * muted, whose own sequencer's notes end first; one passed on (src
 * M6_SRC_POS) goes no further. A note-on from outside also ends the notes the
 * track's sequencer holds. */
static int m6_track(MonoSixHost *c, int t, int key, int vel, int src, M6Msg *out, int n) {
   const int outside = (src & 7) == 0;
   if (!c->poly && c->pos_on[t] && (outside || src == M6_SRC_SEQ))
      for (int i = 0; i < M6_TRACKS; ++i) {
         if (c->to[t][i] == -1) continue;
         if (src == M6_SRC_SEQ && c->mute[i]) continue;
         uint8_t *sent = &c->sent[0x7f * i + key];
         if (vel) {
            if (*sent) continue;
            if (src == M6_SRC_SEQ) n = m6_seq_off(c, i, out, n);
            n = m6_note(c, c->base + i, key, vel, M6_SRC_POS, out, n);
            ++c->sent[(M6_TRACKS - 1) * 0x7f + 127 + i];
            *sent = 1;
         } else {
            n = m6_note(c, c->base + i, key, 0, M6_SRC_POS, out, n);
            *sent = 0;
         }
      }
   /* the arpeggiator takes the keys and the sequencer's notes; what it plays comes back as M6_SRC_ARP */
   if (vel && outside && c->arp_set[c->pattern][t].mode) {
      if (!c->keys[t]) n = m6_seq_off(c, t, out, n);
      if (c->poly) c->arp_seq = 0;
      n = m6_arp_on(c, t, key, 0, out, n);
      ++c->keys[t];
      return n;
   }
   if (vel && (src & 5) == 1 && c->arp_set[c->pattern][t].mode) {
      if (c->poly) c->arp_seq = 1;
      return m6_arp_on(c, t, key, 1, out, n);
   }
   if (!vel && c->arp[t].mode && (outside || (src & 1))) {
      if (outside && --c->keys[t] < 0) c->keys[t] = 0;
      return m6_arp_off(c, t, key, out, n);
   }
   /* POLY (the handler's branches on 0x2bff12): what the arpeggiators did not take goes to the poly track's voice allocator
      (0x2449ba, 0x2448e2), if it is the poly track's: a key on its channel, its sequencer's note, its arpeggiator's. A note
      on another track's channel goes nowhere; one sent on by AUTO TRACK or MULTI TRIG (source 8) is the allocator's whatever
      its track. */
   if (c->poly) return src == M6_SRC_AUTO || t == c->poly_track ? m6_put(c, out, n, vel != 0, c->poly_track, key, vel, src, key) : n;
   if (vel && outside) n = m6_seq_off(c, t, out, n);
   if (vel) c->trn[t] = src & 1 ? c->seq_tr[t] * 2048 / 12 : 0;   /* a note of the sequencer keeps the sequence's transpose; any other ends it */
   const int note = m6_moved(c, t, key);   /* TRIG POS passed the note on as it came; from here on it is the track's */
   if (note < 0) return n;
   int *held = &c->held[t][note];
   if (vel) {
      if (++*held != 1) n = m6_put(c, out, n, 0, t, note, 0, src, key);   /* still held: let go first */
      if (outside) ++c->keys[t];
      return m6_put(c, out, n, 1, t, note, vel, src, key);
   }
   if (outside && --c->keys[t] < 0) c->keys[t] = 0;
   if (--*held == 0) n = m6_put(c, out, n, 0, t, note, 0, src, key);
   if (*held < 0) *held = 0;
   return n;
}

/* MULTI TRIG's tracks: all six, or SPLIT KEY's side of the keyboard. A muted
 * track gets no note-on. A mute begins as state 2, in which note-offs still pass, and becomes state 1 at the first one
 * that leaves the track with no key held.
 * shortcut: in POLY the list is the allocator's to empty, after this; state 2 then lasts one note-off longer. */
static int m6_multi(MonoSixHost *c, int key, int vel, M6Msg *out, int n) {
   int from = 0, to = M6_TRACKS;
   if (c->mode == M6_SPLIT_KEY) { if (key < c->split_key) to = c->split_track; else from = c->split_track; }
   for (int t = from; t < to; ++t)
      if (vel ? c->mute[t] == 0 : c->mute[t] != 1) {
         n = m6_note(c, c->base + t, key, vel, M6_SRC_AUTO, out, n);
         if (!vel && c->mute[t] == 2 && c->count[t] == 0) c->mute[t] = 1;
      }
   if (c->mode != M6_ALL_TRK) return n;
   if (vel) { c->env = c->env_a = 1; ++c->multi_held; }
   else if (--c->multi_held == 0) c->env = c->env_a = 2;
   return n;
}

/* A track muted or opened (0x247a94; mute mode's keys, and controller 3 on the track's channel). Muting ends the notes
 * the track's sequencer holds; with none held it releases the AMP envelope whatever holds it, a key from outside too
 * (but with the arpeggiator in SID: that is stopped, its list emptied).
 * A muted track's sequencer plays no step and sets no lock (0x234062, 0x2313c4); notes on its own channel still play. */
static int m6_mute(MonoSixHost *c, int t, int on, M6Msg *out, int n) {
   if (!on) { c->mute[t] = 0; return n; }
   c->mute[t] = 2;
   const int held = c->seq_n[t] && *c->seq_n[t];
   if (held) n = m6_seq_off(c, t, out, n);
   if (c->arp[t].mode == M6_ARP_SID) { m6_arp_reset(c, t); return n; }   /* a SID arpeggiator's list goes instead, and its envelope is left */
   return held ? n : m6_put(c, out, n, M6_CUT, t, 0, 0, M6_SRC_SEQ, 0);
}

/* The note handler: a note-on (vel > 0) or note-off on MIDI channel ch from
 * src. out takes up to M6_OUT messages in the order the OS makes them; n is
 * how many are there already. Returns the new count. */
static int m6_note(MonoSixHost *c, int ch, int key, int vel, int src, M6Msg *out, int n) {
   const int own = ch >= c->base && ch < c->base + M6_TRACKS;
   if (src == M6_SRC_MIDI) {
      if (ch == c->multi_ch) return c->mode <= M6_SPLIT_KEY ? m6_multi(c, key, vel, out, n) : n;
      if (ch == c->auto_ch && (c->auto_first || !own)) {   /* to the track selected, the note-off where the note-on went */
         if (!vel) {
            if (c->auto_key[key] < 0) return n;
            c->auto_key[key] = -1;
            /* The OS keeps each such note's source for its note-off, and note 127's in the byte that is index -1 of
               track 1's list: a key played alone on track 1 since has put its number there. From 32 up that reads as a
               MIDI track, and the note-off is lost: the track's note 127 hangs until it is played again.
               shortcut: a number below 32 there is taken as it was; the OS's handler takes other ways with it, not traced. */
            if (key == 127 && (c->high[0] & 0xe0)) return n;
            return m6_note(c, c->auto_ch_of[key], key, 0, M6_SRC_AUTO, out, n);
         }
         c->auto_key[key] = (int8_t)key;
         if (key == 127) c->high[0] = M6_SRC_AUTO;   /* where the OS keeps this note's source: track 1's list at index -1 */
         c->auto_ch_of[key] = (int8_t)(c->base + c->shown);
         return m6_note(c, c->base + c->shown, key, vel, M6_SRC_AUTO, out, n);
      }
   }
   return own ? m6_track(c, ch - c->base, key, vel, src, out, n) : n;
}

#endif
