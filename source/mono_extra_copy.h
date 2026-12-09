/* mono_extra_copy.h - Mono Extra: COPY, CLEAR and PASTE (FUNCTION + REC, PLAY, STOP; with a trig held or SCALE held,
 * those keys alone) and their UNDO. Part of mono_extra_ui.h.
 * What is meant follows from what is open (0x2238f4): a held trig's note, with SCALE held the track page, a settings
 * window's own object, else SUPER COPY's choice: MACHINE, MELODY, TRACK or PATTERN, done when the key is let go.
 * The rule for UNDO is the OS's (0x202ba4, 0x202e36, 0x26a300): the same key again undoes, unless another pattern
 * plays by then or one of the keys the OS counts was pressed in between.
 * Each object is kept as bytes of the plug-in's own; a pattern as the unit's image, which is what the unit copies.
 * SPDX-License-Identifier: GPL-3.0-only */

enum { XO_NOTE, XO_PAGE, XO_MACHINE, XO_MELODY, XO_TRACK, XO_PATTERN, XO_ARP, XO_TRANSPOSE, XO_SWING, XO_SLIDE,
       XO_KIT, XO_ASSIGN, XO_GLOBAL, XO_SONG_ROW, XO_SONG, XO_MTRACK, XO_COUNT };
_Static_assert(XO_COUNT <= 16, "Extra.clip and Extra.undo hold sixteen objects");
enum { XA_COPY, XA_CLEAR, XA_PASTE };
enum { XO_MTRACK_CELLS = 8 * (UI_MASKS + 2) + MS_SET + MT_STEPS * (1 + UI_CHORD + MS_PARAMS),   /* a MIDI track of a pattern (ms_track_get) */
       XO_MTRACK_SIZE = XO_MTRACK_CELLS + sizeof(uint16_t) * (1 + MS_MORE) };                 /* and its notes past a step's sixth (mo_pull) */
static void ms_track_get(const Extra *x, int k, int m, uint8_t *w);   /* in mono_extra_mseq.h */
static void ms_track_put(Extra *x, int k, int m, const uint8_t *r);
static const char *const xo_name[XO_COUNT] = {"NOTE", "PAGE", "MACHINE", "MELODY", "TRACK", "PATTERN", "ARPEGGIO", "TRANSPOSE", "SWING TRACK", "SLIDE TRACK",
                                              "KIT", "ASSIGN", "GLOBAL", "SONG ROW", "SONG", "MIDI TRACK"};

/* A track's steps in a pattern, with what the pattern keeps for that track beside them. */
typedef struct {
   uint64_t mask[UI_MASKS], swing, slide;
   uint8_t pitch[MT_STEPS], chord[MT_STEPS][UI_CHORD];
   int8_t lock[MT_STEPS][MT_LOCKS];
   int8_t transpose[3], arp[SU_ARP_PER], rhythm[16];   /* TRACK transpose, SCALE, KEY; the arpeggiator and its rhythm track */
   uint16_t more_n, more[MS_MORE];                     /* a MIDI track's notes past a step's sixth, step | note << 9 (mo_pull) */
} XSeq;
/* A track's machine with its pages, its KIT ASSIGN rows and its trig settings. */
typedef struct { uint8_t machine, page[P_LEVEL], assign[12], joy[SU_JOY_PER], trig[5]; } XMachine;
typedef struct { uint64_t mask[UI_MASKS]; uint8_t pitch, chord[UI_CHORD]; int8_t lock[MT_LOCKS]; uint16_t more_n; uint8_t more[MS_MORE]; } XNote;
typedef struct { XSeq seq; XMachine machine; } XTrack;
static const size_t xo_size[XO_COUNT] = {sizeof(XNote), sizeof(XSeq), sizeof(XMachine), sizeof(XSeq), sizeof(XTrack), MX_PATTERN_SIZE, SU_ARP_PER + 16, 3, 8, 8,
                                         MX_KIT_SIZE + 1, 12 + SU_JOY_PER, MX_SLOT, SG_ROW, SG_SIZE, XO_MTRACK_SIZE};

static void cc_scene_set(Extra *x, int k, int i, int v) {   /* a pattern's setting, shown by the parameters when it plays */
   Super *u = mx_su(x);
   atomic_store_explicit(&u->scene[k][i], (int8_t)v, memory_order_relaxed);
   atomic_store(&u->scene_fresh, true);
   mx_told(u);
}
static int cc_scene_get(const Extra *x, int k, int i) { return atomic_load_explicit(&mx_su(x)->scene[k][i], memory_order_relaxed); }

static void cc_seq_get(Extra *x, int t, XSeq *q) {
   Super *u = mx_su(x);
   su_scene_sync(u);   /* what the parameters say of the playing pattern first */
   const int k = mx_pattern_now(x);
   const MtPattern *p = &mx_tr(x, t)->ui.pat[k];
   q->more_n = 0;
   for (int m = 0; m < UI_MASKS; ++m) q->mask[m] = pat_mask(p, m);
   q->swing = atomic_load(&u->swing[k][t]);
   q->slide = atomic_load(&u->slide[k][t]);
   for (int s = 0; s < MT_STEPS; ++s) {
      q->pitch[s] = atomic_load_explicit(&p->pitch[s], memory_order_relaxed);
      for (int c = 0; c < UI_CHORD; ++c) q->chord[s][c] = atomic_load_explicit(&p->chord[s][c], memory_order_relaxed);
      for (int i = 0; i < MT_LOCKS; ++i) q->lock[s][i] = atomic_load_explicit(&p->lock[s][i], memory_order_relaxed);
   }
   for (int i = 0; i < 3; ++i) q->transpose[i] = (int8_t)cc_scene_get(x, k, 1 + SU_TRACKS * i + t);
   for (int i = 0; i < SU_ARP_PER; ++i) q->arp[i] = (int8_t)cc_scene_get(x, k, SU_SCENE_V10 + SU_ARP_PER * t + i);
   for (int i = 0; i < 16; ++i) q->rhythm[i] = atomic_load(&u->rhythm[k][t][i]);
}
enum { CS_TRIGS = 1, CS_NOTES = 2, CS_LOCKS = 4, CS_SWING = 8, CS_SLIDE = 16, CS_TRANSPOSE = 32, CS_ARP = 64, CS_ALL = 127 };
static void cc_seq_put(Extra *x, int t, const XSeq *q, unsigned what) {
   Super *u = mx_su(x);
   const int k = mx_pattern_now(x);
   MtPattern *p = &mx_tr(x, t)->ui.pat[k];
   su_scene_sync(u);
   if (what & CS_TRIGS) for (int m = 0; m < UI_MASKS; ++m) atomic_store_explicit(&p->mask[m], q->mask[m], memory_order_relaxed);
   if (what & CS_SWING) atomic_store(&u->swing[k][t], q->swing);
   if (what & CS_SLIDE) atomic_store(&u->slide[k][t], q->slide);
   for (int s = 0; s < MT_STEPS; ++s) {
      if (what & CS_NOTES) {
         atomic_store_explicit(&p->pitch[s], q->pitch[s], memory_order_relaxed);
         for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&p->chord[s][c], q->chord[s][c], memory_order_relaxed);
      }
      if (what & CS_LOCKS) for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&p->lock[s][i], q->lock[s][i], memory_order_relaxed);
   }
   if (what & CS_TRANSPOSE) for (int i = 0; i < 3; ++i) cc_scene_set(x, k, 1 + SU_TRACKS * i + t, q->transpose[i]);
   if (what & CS_ARP) {
      for (int i = 0; i < SU_ARP_PER; ++i) cc_scene_set(x, k, SU_SCENE_V10 + SU_ARP_PER * t + i, q->arp[i]);
      for (int i = 0; i < 16; ++i) atomic_store(&u->rhythm[k][t][i], q->rhythm[i]);
   }
   atomic_store_explicit(&mx_tr(x, t)->pattern_loaded, true, memory_order_relaxed);   /* the locks sounding are stale */
}
static void cc_seq_empty(XSeq *q) {   /* a cleared pattern's track (0x22d0b8) */
   static const int8_t arp[SU_ARP_PER] = {0, 5, 0, 0, 0, 7, 1, 1, 1};
   memset(q, 0, sizeof *q);
   q->swing = 0xaaaaaaaaull;
   memset(q->pitch, UI_NO_PITCH, sizeof q->pitch);
   memset(q->chord, UI_NO_PITCH, sizeof q->chord);
   memset(q->lock, -1, sizeof q->lock);
   memcpy(q->arp, arp, sizeof arp);
   memset(q->rhythm, 64, sizeof q->rhythm);
}

/* A MIDI track's steps held as a track's are, for TRACK PAGE COPY: a track and a MIDI track share the copied page. Seen on
 * the unit: a MIDI track's NOTE trigs come to a track as AMP, FILT and LFO trigs, a track's step with all three is a NOTE,
 * NOTE OFF and lock-only trigs and the notes go as they are, and locks do not cross (cc_put). */
static void cc_mseq_get(Extra *x, int m, XSeq *q) {
   const int k = mx_pattern_now(x);
   const MtPattern *p = &x->mpat[m][k];
   cc_seq_empty(q);
   q->mask[0] = q->mask[1] = q->mask[2] = pat_mask(p, 0);
   q->mask[3] = pat_mask(p, 3);
   q->mask[4] = pat_mask(p, 4);
   q->swing = atomic_load(&x->mswing[k][m]);
   q->slide = atomic_load(&x->mslide[k][m]);
   for (int s = 0; s < MT_STEPS; ++s) {
      q->pitch[s] = atomic_load_explicit(&p->pitch[s], memory_order_relaxed);
      for (int c = 0; c < UI_CHORD; ++c) q->chord[s][c] = atomic_load_explicit(&p->chord[s][c], memory_order_relaxed);
      for (int i = 0; i < MS_PARAMS; ++i) q->lock[s][i] = atomic_load_explicit(&p->lock[s][i], memory_order_relaxed);
   }
   q->more_n = (uint16_t)mo_pull(x, k, m, q->more);
}
static void cc_mseq_put(Extra *x, int m, const XSeq *q) {
   const int k = mx_pattern_now(x);
   MtPattern *p = &x->mpat[m][k];
   atomic_store(&p->mask[0], q->mask[0] & q->mask[1] & q->mask[2]);
   atomic_store(&p->mask[1], 0);
   atomic_store(&p->mask[2], 0);
   atomic_store(&p->mask[3], q->mask[3]);
   atomic_store(&p->mask[4], q->mask[4]);
   atomic_store(&x->mswing[k][m], q->swing);
   atomic_store(&x->mslide[k][m], q->slide);
   for (int s = 0; s < MT_STEPS; ++s) {
      atomic_store(&p->pitch[s], q->pitch[s]);
      for (int c = 0; c < UI_CHORD; ++c) atomic_store(&p->chord[s][c], q->chord[s][c]);
      for (int i = 0; i < MS_PARAMS; ++i) atomic_store(&p->lock[s][i], q->lock[s][i]);
   }
   mo_push(x, k, m, q->more, q->more_n);
}

static void cc_machine_get(Extra *x, int t, XMachine *m) {
   const Plugin *p = mx_tr(x, t);
   m->machine = (uint8_t)p->machine;
   for (int i = 0; i < P_LEVEL; ++i) m->page[i] = (uint8_t)lrint(value(p, i));
   for (int i = 0; i < 12; ++i) m->assign[i] = (uint8_t)lrint(value(p, P_ASSIGN + i));
   for (int i = 0; i < SU_JOY_PER; ++i) m->joy[i] = (uint8_t)mx_own(x, SU_JOY + SU_JOY_PER * t + i);
   m->trig[0] = (uint8_t)mx_own(x, SU_PORTA + t);
   for (int i = 0; i < 3; ++i) m->trig[1 + i] = (uint8_t)mx_own(x, SU_LEGATO + SU_TRACKS * i + t);
   m->trig[4] = (uint8_t)mx_own(x, SU_TRIG_POS + t);
}
static void cc_machine_put(Extra *x, int t, const XMachine *m) {
   if (mx_tr(x, t)->machine != m->machine) mx_set(x, SU_PER * t + SU_MACHINE, m->machine);
   for (int i = 0; i < P_LEVEL; ++i) mx_put(x, t, i, m->page[i]);
   for (int i = 0; i < 12; ++i) mx_put(x, t, P_ASSIGN + i, m->assign[i]);
   for (int i = 0; i < SU_JOY_PER; ++i) mx_set(x, SU_JOY + SU_JOY_PER * t + i, m->joy[i]);
   mx_set(x, SU_PORTA + t, m->trig[0]);
   for (int i = 0; i < 3; ++i) mx_set(x, SU_LEGATO + SU_TRACKS * i + t, m->trig[1 + i]);
   mx_set(x, SU_TRIG_POS + t, m->trig[4]);
}
/* CLEAR MACHINE (0x214bf0): GND SIN with every page at a new kit's values. */
static void cc_machine_empty(Extra *x, XMachine *m) {
   (void)x;
   memset(m, 0, sizeof *m);
   m->machine = MT_SIN;
   for (int i = 0; i < P_LEVEL; ++i) m->page[i] = (uint8_t)def_of(MT_SIN, i);
   m->page[P_AMP + 2] = m->page[P_AMP + 3] = 64;   /* the unit's DEC and REL: the plug-in's own default holds an effect open */
   for (int i = 0; i < 12; ++i) m->assign[i] = (uint8_t)def_of(MT_SIN, P_ASSIGN + i);
   for (int i = 0; i < SU_JOY_PER; ++i) m->joy[i] = su_joy_def[i];
   m->trig[0] = m->trig[1] = m->trig[2] = m->trig[3] = 1;
}

static void cc_note_get(Extra *x, int s, XNote *n) {
   const MtPattern *p = gr_pat(x);
   for (int m = 0; m < UI_MASKS; ++m) n->mask[m] = pat_mask(p, m) >> s & 1;
   n->pitch = atomic_load_explicit(&p->pitch[s], memory_order_relaxed);
   for (int c = 0; c < UI_CHORD; ++c) n->chord[c] = atomic_load_explicit(&p->chord[s][c], memory_order_relaxed);
   for (int i = 0; i < MT_LOCKS; ++i) n->lock[i] = atomic_load_explicit(&p->lock[s][i], memory_order_relaxed);
   n->more_n = 0;
   for (int note; n->more_n < MS_MORE && (note = mo_note(x, p, s, n->more_n, -1, false)) >= 0;) n->more[n->more_n++] = (uint8_t)note;
}
static void cc_note_put(Extra *x, int s, const XNote *n) {
   MtPattern *p = gr_pat(x);
   for (int m = 0; m < UI_MASKS; ++m) {
      if (n->mask[m]) atomic_fetch_or_explicit(&p->mask[m], 1ull << s, memory_order_relaxed);
      else atomic_fetch_and_explicit(&p->mask[m], ~(1ull << s), memory_order_relaxed);
   }
   atomic_store_explicit(&p->pitch[s], n->pitch, memory_order_relaxed);
   for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&p->chord[s][c], n->chord[c], memory_order_relaxed);
   for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&p->lock[s][i], n->lock[i], memory_order_relaxed);
   int m, k;
   MsMore *o = mo_of(x, p, &m, &k);
   while (mo_note(x, p, s, 0, -1, true) >= 0) {}
   if (o && n->chord[UI_CHORD - 1] != UI_NO_PITCH && mo_lock(o)) {
      for (int i = 0; i < n->more_n; ++i) mo_insert(o, m, s, n->more[i]);
      mo_unlock(o);
   }
}

static void ms_image(const Extra *x, int k, uint8_t *b);   /* the MIDI tracks' part of a pattern (mono_extra_mseq.h) */
static void ms_take(Extra *x, int k, const uint8_t *b);
/* An object as it is now, into b; where: the step (NOTE), the track page (PAGE), the place in the memory (KIT, GLOBAL, SONG) or the row (SONG ROW). */
static void cc_get(Extra *x, int o, int where, uint8_t *b) {
   Super *u = mx_su(x);
   const int t = x->track, k = mx_pattern_now(x);
   XSeq q;
   XMachine m;
   switch (o) {
   case XO_KIT: b[0] = u->kit_has[where]; memcpy(b + 1, u->kit[where], MX_KIT_SIZE); break;
   case XO_ASSIGN: cc_machine_get(x, t, &m); memcpy(b, m.assign, 12); memcpy(b + 12, m.joy, SU_JOY_PER); break;
   case XO_GLOBAL: memcpy(b, x->glob[where], MX_SLOT); break;
   case XO_SONG_ROW: for (int f = 0; f < SG_ROW; ++f) b[f] = (uint8_t)sg_b(x, where, f); break;
   case XO_SONG: if (where < 0) sg_out(x, b); else memcpy(b, x->songs[where], SG_SIZE); break;   /* -1: the active song */
   case XO_MTRACK: {
      uint16_t more[1 + MS_MORE];
      ms_track_get(x, k, t, b);
      more[0] = (uint16_t)mo_pull(x, k, t, more + 1);
      memcpy(b + XO_MTRACK_CELLS, more, sizeof more);
   } break;
   case XO_NOTE: cc_note_get(x, where, (XNote *)(void *)b); break;
   case XO_PAGE: if (x->midi) { cc_mseq_get(x, t, (XSeq *)(void *)b); break; }   /* fall through */
   case XO_MELODY: cc_seq_get(x, t, (XSeq *)(void *)b); break;
   case XO_MACHINE: cc_machine_get(x, t, (XMachine *)(void *)b); break;
   case XO_TRACK: cc_seq_get(x, t, &((XTrack *)(void *)b)->seq); cc_machine_get(x, t, &((XTrack *)(void *)b)->machine); break;
   case XO_PATTERN: su_scene_sync(u); su_pat_image(u, k, b); ms_image(x, k, b); break;
   default:
      cc_seq_get(x, t, &q);
      if (o == XO_ARP) { memcpy(b, q.arp, SU_ARP_PER); memcpy(b + SU_ARP_PER, q.rhythm, 16); }
      else if (o == XO_TRANSPOSE) memcpy(b, q.transpose, 3);
      else memcpy(b, o == XO_SWING ? &q.swing : &q.slide, 8);
   }
}
/* Bytes of an object put back or pasted. A page's are only its sixteen steps; a melody's only trigs and notes. */
static void cc_put(Extra *x, int o, int where, const uint8_t *b, bool undo) {
   Super *u = mx_su(x);
   const int t = x->track, k = mx_pattern_now(x);
   XSeq q;
   XMachine m;
   switch (o) {
   case XO_KIT: u->kit_has[where] = b[0]; memcpy(u->kit[where], b + 1, MX_KIT_SIZE); break;
   case XO_ASSIGN: cc_machine_get(x, t, &m); memcpy(m.assign, b, 12); memcpy(m.joy, b + 12, SU_JOY_PER); cc_machine_put(x, t, &m); break;
   case XO_GLOBAL: memcpy(x->glob[where], b, MX_SLOT); if (where == x->slot) gl_apply(x); break;
   case XO_SONG_ROW: for (int f = 0; f < SG_ROW; ++f) sg_w(x, where, f, b[f]); break;
   case XO_MTRACK: {
      uint16_t more[1 + MS_MORE];
      memcpy(more, b + XO_MTRACK_CELLS, sizeof more);
      ms_track_put(x, k, t, b);
      mo_push(x, k, t, more + 1, more[0] > MS_MORE ? MS_MORE : more[0]);
   } break;
   case XO_SONG:   /* the active song only while it is stopped (0x249f06) */
      if (where >= 0) memcpy(x->songs[where], b, SG_SIZE); else if (sg_stopped(x)) sg_in(x, b);
      break;
   case XO_NOTE: cc_note_put(x, where, (const XNote *)(const void *)b); break;
   case XO_PAGE: {
      const XSeq *from = (const XSeq *)(const void *)b;
      const uint64_t page = 0xffffull << (16 * where);
      const bool cross = !undo && x->clip_midi != x->midi;   /* a track's page onto a MIDI track or the other way: no locks */
      if (x->midi) cc_mseq_get(x, t, &q); else cc_seq_get(x, t, &q);
      for (int m = 0; m < UI_MASKS; ++m) q.mask[m] = (q.mask[m] & ~page) | (from->mask[m] & page);
      q.swing = (q.swing & ~page) | (from->swing & page);   /* the page's swing and slide steps are part of it (0x236672) */
      q.slide = (q.slide & ~page) | (from->slide & page);
      for (int s = 16 * where; s < 16 * where + 16; ++s) {
         q.pitch[s] = from->pitch[s];
         memcpy(q.chord[s], from->chord[s], UI_CHORD);
         if (cross) memset(q.lock[s], -1, MT_LOCKS); else memcpy(q.lock[s], from->lock[s], MT_LOCKS);
      }
      if (x->midi) {   /* the page's notes past a step's sixth: its own go, the copied page's come (a track's page has none) */
         int n = 0;
         for (int i = 0; i < q.more_n; ++i) if ((q.more[i] & 63) / 16 != where) q.more[n++] = q.more[i];
         for (int i = 0; i < from->more_n && n < MS_MORE; ++i) if ((from->more[i] & 63) / 16 == where) q.more[n++] = from->more[i];
         q.more_n = (uint16_t)n;
      }
      if (x->midi) cc_mseq_put(x, t, &q); else cc_seq_put(x, t, &q, CS_TRIGS | CS_NOTES | CS_LOCKS | CS_SWING | CS_SLIDE);
   } break;
   case XO_MELODY: cc_seq_put(x, t, (const XSeq *)(const void *)b, undo ? CS_ALL : CS_TRIGS | CS_NOTES); break;
   case XO_MACHINE: cc_machine_put(x, t, (const XMachine *)(const void *)b); break;
   case XO_TRACK: cc_seq_put(x, t, &((const XTrack *)(const void *)b)->seq, CS_ALL); cc_machine_put(x, t, &((const XTrack *)(const void *)b)->machine); break;
   case XO_PATTERN:
      if (!u->pat_raw[k]) u->pat_raw[k] = malloc(MX_PATTERN_SIZE);
      if (u->pat_raw[k]) memcpy(u->pat_raw[k], b, MX_PATTERN_SIZE);
      su_pat_take(u, k, b);
      ms_take(x, k, b);
      mx_told(u);
      break;
   default:
      cc_seq_get(x, t, &q);
      if (o == XO_ARP) { memcpy(q.arp, b, SU_ARP_PER); memcpy(q.rhythm, b + SU_ARP_PER, 16); }
      else if (o == XO_TRANSPOSE) memcpy(q.transpose, b, 3);
      else memcpy(o == XO_SWING ? &q.swing : &q.slide, b, 8);
      cc_seq_put(x, t, &q, o == XO_ARP ? CS_ARP : o == XO_TRANSPOSE ? CS_TRANSPOSE : o == XO_SWING ? CS_SWING : CS_SLIDE);
   }
}
/* An object cleared: its bytes as they are made empty, then put. */
static void cc_clear(Extra *x, int o, int where, uint8_t *b) {
   XSeq q;
   XMachine m;
   cc_seq_empty(&q);
   switch (o) {
   case XO_KIT: b[0] = 0; break;
   case XO_ASSIGN: cc_machine_empty(x, &m); memcpy(b, m.assign, 12); memcpy(b + 12, m.joy, SU_JOY_PER); break;
   case XO_GLOBAL: gl_default(b); break;
   case XO_SONG_ROW:   /* 0x23e7d4: the pattern and the tracks' transposes stay; a LOOP becomes a HALT */
      if (b[R_PAT] == SG_LOOP) b[R_TO] = (uint8_t)where;
      else { b[R_TO] = b[R_MUTE] = b[R_MIDI] = b[R_OF] = b[R_TRN] = 0; b[R_END] = (uint8_t)se_len(x, mx_pattern_now(x)); }
      b[1] = b[R_REP] = 0;
      b[R_BPM] = b[R_BPM + 1] = 0xff;
      break;
   case XO_MTRACK: ms_track_put(x, mx_pattern_now(x), x->track, NULL); cc_get(x, XO_MTRACK, where, b); return;
   case XO_SONG: {   /* a place of the memory keeps its name's letters after the first (0x23d6b4) */
      uint8_t name[SG_NAME];
      memcpy(name, b, SG_NAME);
      sg_empty(b, where < 0);
      if (where >= 0) memcpy(b + 1, name + 1, SG_NAME - 1);
   } break;
   case XO_NOTE: memset(((XNote *)(void *)b)->lock, -1, MT_LOCKS); break;                 /* CLEAR NOTE LOCKS: the note and its trigs stay (0x234f9a) */
   case XO_PAGE: q.swing = 0; memcpy(b, &q, sizeof q); break;   /* every mask's sixteen steps, the swing track's too (0x2363c8) */
   case XO_MELODY: {   /* CLEAR LOCKS (0x237192): the track's locks, slide, swing, transpose and arpeggiator */
      XSeq *m = (XSeq *)(void *)b;
      memcpy(m->lock, q.lock, sizeof q.lock);
      m->slide = 0;
      m->swing = 0;
      memset(m->transpose, 0, 3);
      memcpy(m->arp, q.arp, sizeof q.arp);
      memcpy(m->rhythm, q.rhythm, sizeof q.rhythm);
      cc_put(x, o, where, b, true);
      return;
   }
   case XO_MACHINE: cc_machine_empty(x, (XMachine *)(void *)b); break;
   case XO_TRACK: memcpy(&((XTrack *)(void *)b)->seq, &q, sizeof q); break;                 /* CLEAR TRACK: its steps; the machine stays (0x2354ec) */
   case XO_PATTERN: { const uint8_t kit = b[XP_KIT]; mx_pattern_clear(b); b[XP_KIT] = kit; } break;   /* 0x22d0b8 keeps the pattern's kit */
   case XO_ARP: memcpy(b, q.arp, SU_ARP_PER); memcpy(b + SU_ARP_PER, q.rhythm, 16); break;
   default: memset(b, 0, xo_size[o]);
   }
   cc_put(x, o, where, b, true);
}

static uint8_t *cc_room(uint8_t **p, int o) { if (!*p) *p = calloc(1, xo_size[o]); return *p; }
static void cc_say(Extra *x, const char *verb, int o) {
   char text[24];
   if (o == XO_SONG && x->cc_where < 0) snprintf(text, sizeof text, "%s ACTIVE SONG", verb);
   else if (o == XO_GLOBAL) snprintf(text, sizeof text, "%s GLOBAL #%d", !strcmp(verb, "PASTE") ? "PASTE TO" : verb, x->cc_where + 1);
   else snprintf(text, sizeof text, "%s %s", verb, xo_name[o]);
   mx_message(x, o == XO_NOTE && !strcmp(verb, "CLEAR") ? "CLEAR NOTE LOCKS" : o == XO_MELODY && !strcmp(verb, "CLEAR") ? "CLEAR LOCKS" : text);
}
/* One of the three done to an object, or undone. */
static void cc_do(Extra *x, int act, int o, int where, bool undo) {
   x->cc_where = where;
   uint8_t *clip = cc_room(&x->clip[o], o), *old = cc_room(&x->undo[o], o), *now = malloc(xo_size[o]);
   if (!clip || !old || !now) { free(now); return; }
   if (undo) {
      if (!x->undo_full[o]) mx_message(x, "CANT UNDO");
      else { cc_put(x, o, where, old, true); cc_say(x, "UNDO", o); }
   } else if (act == XA_COPY) { cc_get(x, o, where, clip); x->clip_full[o] = true; if (o == XO_PAGE) x->clip_midi = x->midi; cc_say(x, "COPY", o); }
   else if (act == XA_PASTE && !x->clip_full[o]) { char text[24]; snprintf(text, sizeof text, "%s NOT PASTED", xo_name[o]); mx_message(x, text); }
   else {
      cc_get(x, o, where, old);
      x->undo_full[o] = true;
      if (act == XA_PASTE) {
         if (o == XO_MELODY) { cc_get(x, o, where, now); cc_clear(x, o, where, now); }   /* PASTE MELODY clears the locks first (0x23c2ac) */
         cc_put(x, o, where, clip, false);
         cc_say(x, "PASTE", o);
      } else { cc_get(x, o, where, now); cc_clear(x, o, where, now); cc_say(x, "CLEAR", o); }
   }
   free(now);
   if (act != XA_COPY || undo) gr_changed(x, undo ? "Undo" : act == XA_PASTE ? "Paste" : "Clear");
}

/* The OS's count of what happened since the last of these (0x2574ce) and the action it was (0x26a300). */
static int cc_since(Extra *x, int act) { if (x->cc_last != act) ++x->cc_count; return x->cc_count; }   /* 0x202ba4 */
/* A settings window's object or a held trig's note, at once (0x202bc8, 0x20347c, 0x202e56). */
static void cc_window(Extra *x, int act, int o, int where) {
   if (act == XA_COPY) { cc_do(x, act, o, where, false); return; }
   const bool undo = cc_since(x, act) == 0;
   cc_do(x, act, o, where, undo);
   if (!x->cc_count) ++x->cc_count; else x->cc_count = 0;
   x->cc_last = act;
}
/* The track page with SCALE held, and SUPER COPY's choice when its key is let go (0x222e1c). */
static void cc_super(Extra *x, int act, int o, int where) {
   const int k = mx_pattern_now(x);
   const bool undo = act != XA_COPY && cc_since(x, act) == 0 && k == x->cc_pattern;
   cc_do(x, act, o, where, undo);
   if (undo) { x->cc_pattern = -1; ++x->cc_count; }
   else if (act != XA_COPY) { x->cc_pattern = k; x->cc_count = 0; }
   x->cc_last = act;
}
/* What REC, PLAY or STOP mean as COPY, CLEAR or PASTE just now, or false: they are the transport's. */
static bool cc_key(Extra *x, int b, bool down) {
   static const int scope[4] = {XO_MACHINE, XO_MELODY, XO_TRACK, XO_PATTERN};
   const int act = b == XB_REC ? XA_COPY : b == XB_PLAY ? XA_CLEAR : XA_PASTE;
   if (!down) {   /* SUPER COPY is done when its key is let go */
      if (!x->cc_armed || x->cc_key != b) return false;
      x->cc_armed = false;
      mx_win_shut_one(x, W_SUPER);
      cc_super(x, x->cc_act, scope[x->cc_scope], 0);
      return true;
   }
   const int w = mx_top(x), obj = w == W_ARP ? XO_ARP : w == W_TRANSPOSE ? XO_TRANSPOSE : w == W_SWING ? XO_SWING : w == W_SLIDE ? XO_SLIDE : w == W_ASSIGN ? XO_ASSIGN
      : w == W_KIT_LOAD || w == W_KIT_SAVE ? XO_KIT : w == W_GLOBAL ? XO_GLOBAL : w == W_SONG_EDIT ? XO_SONG_ROW : w == W_SONG || w == W_SONG_LOAD || w == W_SONG_SAVE ? XO_SONG : -1;
   const int at = obj == XO_KIT ? x->list_at - (w == W_KIT_LOAD) : obj == XO_GLOBAL ? x->g_at : obj == XO_SONG_ROW ? x->se_row : obj == XO_SONG ? (w == W_SONG ? -1 : x->list_at) : 0;
   if (x->held_step >= 0) { x->drop = 0; cc_window(x, act, XO_NOTE, x->held_step); return true; }
   /* MIDI SEQ mode: COPY, CLEAR, PASTE MIDI TRACK where a track's would be meant, which is while recording; else the
      pattern's, as out of the mode (seen on the unit) */
   if (x->midi && x->down[XB_FUNCTION] && obj < XO_KIT && (x->rec & (XR_GRID | XR_LIVE))) { cc_window(x, act, XO_MTRACK, 0); return true; }
   if (x->down[XB_SCALE]) {
      if (!(x->rec & (XR_GRID | XR_LIVE))) return true;
      x->scale_alone = false;
      cc_super(x, act, XO_PAGE, x->spage);
      return true;
   }
   if (!x->down[XB_FUNCTION]) return false;
   if (obj >= 0) { if (at >= 0 || obj == XO_SONG) cc_window(x, act, obj, at); return true; }   /* (the list's UNDO KIT is no place of the memory) */
   x->cc_scope = w == W_EDIT ? 0 : x->rec & (XR_GRID | XR_LIVE) ? 2 : 3;
   x->cc_act = act;
   x->cc_key = b;
   x->cc_armed = true;
   x->cc_since = x->now;
   cc_say(x, act != XA_COPY && (x->cc_last == act ? x->cc_count : x->cc_count + 1) == 0 && mx_pattern_now(x) == x->cc_pattern ? "UNDO" : act == XA_COPY ? "COPY" : act == XA_CLEAR ? "CLEAR" : "PASTE", scope[x->cc_scope]);
   return true;
}
/* SUPER COPY's box, which opens when the key is held 0.6 s (26 ticks): UP and DOWN choose, EXIT/NO calls it off. */
static void super_draw(Extra *x, uint8_t *l) {
   static const char *const row[4] = {"MACHINE", "MELODY", "TRACK", "PATTERN"};
   static const char *const verb[3] = {"COPY", "CLEAR", "PASTE"};
   char title[24];
   snprintf(title, sizeof title, "%s %s", verb[x->cc_act], row[x->cc_scope]);
   xd_window(l, 15, 4, 98, 54);
   xd_mid(l, XLCD_W, 10, title, XF_FONT_WIDE, 1);
   xf_frame(l, 40, 23, 47, 31, 1);
   const char *label = x->cc_act == XA_COPY ? "SOURCE" : "DEST";
   xf_fill(l, 43, 21, xd_tiny_w(label) + 2, 5, 0);
   xd_tiny(l, 44, 21, label, 1);
   for (int i = 0; i < 4; ++i) {
      if (i == x->cc_scope) xf_fill(l, 42, 27 + 7 * i, 43, 7, 1);
      xd_tiny(l, 44, 28 + 7 * i, row[i], i != x->cc_scope);
   }
}
static bool super_button(Extra *x, int b, bool down) {
   if (b != XB_UP && b != XB_DOWN && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) { x->cc_armed = false; mx_win_close(x); }
   else x->cc_scope = (int)clamp(x->cc_scope + (b == XB_DOWN ? 1 : -1), 0, 3);
   return true;
}
static void cc_tick(Extra *x) {
   if (x->cc_armed && mx_top(x) != W_SUPER && x->now - x->cc_since >= 0.6) { x->msg_until = 0; mx_win_open(x, W_SUPER); }
}
static void cc_free(Extra *x) { for (int o = 0; o < XO_COUNT; ++o) { free(x->clip[o]); free(x->undo[o]); } }
