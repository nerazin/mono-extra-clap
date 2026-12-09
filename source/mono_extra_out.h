/* mono_extra_out.h - Mono Extra: what goes out of MIDI. A queue of the block's messages with their samples, which the
 * host gets at the block's end, and GLOBAL's CONTROL OUT settings: the sequencer's, the arpeggiators' and the
 * keyboard's notes of the six tracks (OUT1), the transport's start and stop, the clock and a pattern's program
 * change (OUT2). Audio thread; part of mono_extra_unit.h.
 * SPDX-License-Identifier: GPL-3.0-only */

/* A message at the sample being made; n bytes of it count. Lost if the block's queue is full. */
static void mx_out(Super *u, int n, int b0, int b1, int b2) {
   Extra *x = u->extra;
   if (x->mo_n >= MX_OUT) return;
   x->mo[x->mo_n++] = (MxOut){u->frame, {(uint8_t)b0, (uint8_t)b1, (uint8_t)b2}, (uint8_t)n};
}
/* The block's messages to the host, in order (su_process, after the parameters' and before a dump). */
static void mx_out_flush(Super *u, const clap_output_events_t *out) {
   Extra *x = u->extra;
   if (!x) return;
   for (int i = 0; i < x->mo_n && out && out->try_push; ++i) {
      const clap_event_midi_t e = {{sizeof e, x->mo[i].time, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0}, 0, {x->mo[i].b[0], x->mo[i].b[1], x->mo[i].b[2]}};
      out->try_push(out, &e.header);
   }
   x->mo_n = 0;
   x->stop_offs = false;
}
/* A note of one of the six tracks, before the note handler has it (su_note). CONTROL OUT1 says for the sequencer's,
 * the arpeggiators' and the panel's keys whether they play the track (INT), go out on its channel (OUT) or both
 * (0x2387e2, 0x234062). Out go only tracks that have a channel, and a sequencer's notes and the panel's keys not while
 * the track's arpeggiator plays them and the arpeggiators go out. True: the note is not the track's to play. */
static bool mx_out_note(Super *u, int channel, int key, int vel, int src) {
   Extra *x = u->extra;
   const int t = channel - u->cpu.base;
   if (t < 0 || t >= SU_TRACKS) return false;
   const int kind = src == M6_SRC_SEQ ? 0 : src == M6_SRC_ARP ? 1 : src == M6_SRC_AUTO && x->panel_note ? 2 : -1;
   if (kind < 0) return false;
   const int mode = atomic_load_explicit(kind == 0 ? &x->out_seq : kind == 1 ? &x->out_arp : &x->out_key, memory_order_relaxed);   /* 0 INT, 1 OUT, 2 INT + OUT */
   if (mode && t < atomic_load_explicit(&x->span, memory_order_relaxed)
       && !(kind == 0 && !vel && x->stop_offs)   /* a stop sent these note-offs itself, before its message */
       && !(kind != 1 && atomic_load_explicit(&x->out_arp, memory_order_relaxed)   /* the panel's keys too, from the first: seen on the unit */
            && (u->cpu.arp[t].mode || (kind == 2 && u->cpu.arp_set[u->cpu.pattern][t].mode))))
      mx_out(u, 3, 0x90 | (channel & 15), key & 127, vel & 127);
   return mode == 1;
}
/* A MIDI clock of the unit's own (its timer, 0x23ae4e). */
static void ms_arp_tick(Super *u);   /* in mono_extra_mseq.h */
static void ms_lfo_tick(Super *u);
/* The arpeggiators' notes that go out (CONTROL OUT1's ARP at OUT or INT+OUT), as the handler listed them. */
static void mx_arp_out(Super *u) {
   MonoSixHost *c = &u->cpu;
   if (u->extra) for (int i = 0; i < c->midi_n; ++i) {
      if (!c->midi[i].nrpn) { mx_out(u, 3, 0x90 | ((c->base + c->midi[i].track) & 15), c->midi[i].key & 127, c->midi[i].vel); continue; }
      mx_out(u, 3, 0xb0 | (c->base & 15), 99, c->midi[i].key & 127);
      mx_out(u, 3, 0xb0 | (c->base & 15), 6, c->midi[i].vel & 127);
   }
   c->midi_n = 0;
}
/* A step's pitch alone, its trigs alone or its release, which the sequencer sends as an NRPN on the base channel (0x70 +
 * track: the pitch; 0x7f: 8 x track + AMP 1, FILT 2, LFO 4; 0x7e: the track), by CONTROL OUT1's SEQUENCER as its notes.
 * True: it is not the track's to play (OUT alone). */
static bool mx_seq_nrpn(void *super, const Plugin *s, int kind, int a) {   /* kind: 0 the pitch a, 1 the trigs a, 2 the release */
   Super *u = super;
   Extra *x = u->extra;
   if (!x) return false;
   const int t = s->base / SU_STRIDE, number = kind == 0 ? 0x70 + t : kind == 1 ? 0x7f : 0x7e, value = kind == 0 ? a : kind == 1 ? 8 * t + a : t;
   const int mode = atomic_load_explicit(&x->out_seq, memory_order_relaxed);
   if (mode && t < atomic_load_explicit(&x->span, memory_order_relaxed)) {
      mx_out(u, 3, 0xb0 | (u->cpu.base & 15), 99, number & 127);
      mx_out(u, 3, 0xb0 | (u->cpu.base & 15), 6, value & 127);
   }
   return mode == 1;
}
static void mx_out_tick(Super *u) {
   Extra *x = u->extra;
   if (x) {   /* CONTROL OUT1 for the arpeggiators' clock */
      const int arp = atomic_load_explicit(&x->out_arp, memory_order_relaxed), seq = atomic_load_explicit(&x->out_seq, memory_order_relaxed);
      u->cpu.arp_int = arp != 1;
      u->cpu.arp_out = arp != 0;
      u->cpu.seq_int = seq != 1;
      u->cpu.seq_out = seq != 0;
      u->cpu.span = atomic_load_explicit(&x->span, memory_order_relaxed);
   }
   if (x && !x->follow && atomic_load_explicit(&x->out_clock, memory_order_relaxed)) mx_out(u, 1, 0xf8, 0, 0);
   ms_arp_tick(u);   /* the MIDI tracks' arpeggiators count the same clocks */
   ms_lfo_tick(u);   /* and an LFO on the MIDI page moves its parameter */
}
/* The transport as it now stands against how it stood: start, continue and stop (0x23487a, 0x2389ca); and the pattern
 * asked for as a program change (0x233cf8), on the base channel or the one set. Once a block, before its samples. */
static void mx_out_transport(Extra *x, Super *u, bool stop_again) {
   u->frame = 0;
   if (!x->follow && atomic_load_explicit(&x->out_transport, memory_order_relaxed)) {
      if (x->run == 1 && x->run_was != 1) mx_out(u, 1, x->run_was == 2 ? 0xfb : 0xfa, 0, 0);
      else if ((x->run != 1 && x->run_was == 1) || stop_again) {
         /* the notes the sequencers hold end before the stop goes out, as on the unit (seq_stop ends them on the tracks in this block) */
         const int mode = atomic_load_explicit(&x->out_seq, memory_order_relaxed), arp = atomic_load_explicit(&x->out_arp, memory_order_relaxed);
         for (int t = 0; t < SU_TRACKS && t < atomic_load_explicit(&x->span, memory_order_relaxed) && mode && x->run_was == 1; ++t)
            for (int i = u->track[t]->seq_nheld - 1; i >= 0 && !(arp && u->cpu.arp[t].mode); --i) mx_out(u, 3, 0x90 | ((u->cpu.base + t) & 15), u->track[t]->seq_held[i] & 127, 0);
         x->stop_offs = x->run_was == 1;
         mx_out(u, 1, 0xfc, 0, 0);
      }
      if (x->spp_out >= 0) mx_out(u, 3, 0xf2, x->spp_out & 127, x->spp_out >> 7 & 127);   /* the song's place, in sixteenths (0x23f104, 0x23f18a) */
   }
   x->spp_out = -1;
   const int prg = atomic_load_explicit(&x->out_prg, memory_order_relaxed), wanted = 16 * (int)lrint(su_value(u, SU_PAT_BANK)) + (int)lrint(su_value(u, SU_PAT_NUMBER));
   if (prg && wanted != x->prg_sent) mx_out(u, 2, 0xc0 | (prg == 1 ? u->cpu.base : prg - 2) % 16, wanted, 0);
   x->prg_sent = wanted;
}
