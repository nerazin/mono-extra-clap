/* Mono Track SUPER, loaded from the built bundle like a host. What the comparison with the firmware cannot see (it takes
 * the plug-in's block words as given): which track a note, a parameter and a state reach, and where its sound comes out.
 * usage: super_test "build/Mono Extra.clap"
 *  - twenty-two single tracks and SUPER; SUPER's parameters (six tracks' and its own) with unique ids, the track in each name; its own
 *    all automatable, which is what Bitwig lists; no remote page holds a hidden one
 *  - a note plays the track of its channel, 1-6, and no other channel plays
 *  - the auto track channel, 1 unless set: its notes play the track shown, before that channel's own track; off, they
 *    do not; a note-off goes to the track its note-on went to, whatever is shown by then
 *  - OUT AB/CD/EF put a track on those outputs; 6xMONO puts track n alone on output n
 *  - NEIBOR: an FX machine hears the track before it, on track 4 track 3 (the other DSP sends it) and on track 1
 *    track 3 as well (its own DSP's last); nothing hears track 6
 *  - INP A+B: an FX machine passes the plug-in's input once its first note has started it, and nothing before
 *  - MACHINE renames a track's SYN knobs, sets them to the machine's defaults and tells the host
 *  - a machine assigned to a running track starts at the track's next note-on, and an effect makes no sound before
 *  - a parameter event reaches its own track only, and reads back
 *  - state: round trip to the same bytes and the same sound; a cut, a wrong and a single track's state refused;
 *    0.24.0's, with no auto track channel, loads with it off
 *  - the kit memory and SysEx: a kit's dump goes into the memory and comes back byte for byte; LOAD KIT puts it into the
 *    parameters (machines, pages, levels, routing, KIT ASSIGN, KIT > TRIG, TRIG POS, MULTI TRIG, MULTI ENV) and the host
 *    is told; a machine not built here loads as an empty track and goes back out as it came; SAVE KIT writes only what a
 *    parameter says otherwise; a wrong checksum, length or version is refused; the state keeps the memory, and a state
 *    of before loads with none
 *  - a pattern's SysEx dump: a cleared pattern asked for; one made with trigs, pitches, a lock, a transpose, swing and a
 *    kit goes in, comes back byte for byte (the MIDI tracks' part with it), plays, and brings its kit when it begins;
 *    a version the unit does not take and a wrong checksum are refused; the state keeps the patterns' kits and images
 *  - Mono Extra's SysEx import (through the plug-in a host is given): a song's dump and a GLOBAL slot's go into the
 *    memory, only of the versions the unit takes; a pattern of versions 2 to 5 is made the newest; the MIDI tracks'
 *    steps come with a pattern; a value out of range is brought into it; a file's dumps go each to its place and are
 *    counted, and the kit to play is loaded
 *  - input, note and automation timing, reset, host buffer sizes and latency at 44.1, 48 and 96 kHz
 *  - its own parameters' texts round trip */
#include <clap/clap.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/mono_extra_panel.h"   /* the unit's memory as the plug-in keeps it, and a file of dumps */
#include "../source/mono_six_sysex.h"   /* to make a dump and to open one: the packing itself is checked against the unit's */

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); exit(1); } } while (0)
enum { NPARAM = 81, TRACKS = 6, STRIDE = 256, OWN = TRACKS * STRIDE, MACHINE = 0, OUT_AB, OUT_CD, OUT_EF, INPUT, PER, ROUTING = TRACKS * PER, EDIT, AUTO,
       MULTI_CH, MULTI_MODE, SPLIT_KEY, SPLIT_TRACK, MENV_ATK, MENV_DEC, MENV_SUS, MENV_REL, POLY, TRIG_POS, PORTA = TRIG_POS + TRACKS, LEGATO = PORTA + TRACKS, MUTE = LEGATO + 3 * TRACKS, PAT_BANK = MUTE + TRACKS, PAT_NUMBER, PAT_NOW, PAT_LINK,
       TR, TR_TRACK = TR + 1, TR_SCALE = TR_TRACK + TRACKS, TR_KEY = TR_SCALE + TRACKS,
       JOY = TR_KEY + TRACKS, JOY_PER = 26, SWING = JOY + JOY_PER * TRACKS,
       ARP, ARP_PER = 9, OWNED = ARP + ARP_PER * TRACKS,   /* a track's: MODE, SPD, PLAY, OJMP, RNGE, LEN, TRIG AMP, FILT, LFO */   /* a track's: R, L, U, D x two rows x PAGE, DEST, ADD, then MIRR R/L, U/D */
       SCENE = 20 + 16 * TRACKS + ARP_PER * TRACKS + 16 * TRACKS,   /* a pattern's record: settings, swing masks, slide masks, arpeggiators, rhythm tracks */
       HEAD = 8 + 8 * OWNED + 2 + 128 * SCENE,   /* the parameters, the record's size, the records */
       AMP_DEC = 10, AMP_REL = 11, AMP_PORT = 15, LEVEL = 56, BEND = 59, BANK = 78, PAT_CHANGE = 79, NUMBER = 80, FRAMES = 22050 };
enum { SAW = 2, PULS = 3, THRU = 8, VO6 = 15, SID = 16, WAVE = 17, BBOX = 18, DDRW = 19, DENS = 20 };
#define T(t, id) ((t) * STRIDE + (id))
#define XU_MASK 0xc0   /* a pattern's MIDI tracks' trigs */
#define O(t, k) (OWN + (t) * PER + (k))

typedef union { clap_event_header_t h; clap_event_param_value_t v; clap_event_note_t n; clap_event_midi_t m; clap_event_midi_sysex_t x; } Event;
typedef struct { clap_input_events_t api; Event v[64]; uint32_t n; } Events;
static uint32_t ev_size(const clap_input_events_t *e) { return ((const Events *)e->ctx)->n; }
static const clap_event_header_t *ev_get(const clap_input_events_t *e, uint32_t i) { return &((const Events *)e->ctx)->v[i].h; }
static int callbacks, info_rescans;
static void c_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; info_rescans += (f & CLAP_PARAM_RESCAN_INFO) != 0; }
static void c_clear(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static void host_cb(const clap_host_t *h) { (void)h; }
static const clap_host_params_t c_params = {c_rescan, c_clear, host_cb};
static const void *c_ext(const clap_host_t *h, const char *id) { (void)h; return !strcmp(id, CLAP_EXT_PARAMS) ? &c_params : NULL; }
static void c_callback(const clap_host_t *h) { (void)h; ++callbacks; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "test", "", "", "1", c_ext, host_cb, host_cb, c_callback};
static const clap_plugin_factory_t *factory, *listed;   /* the tracks' and plain SUPER's; the one a host is given, Mono Extra's */

typedef struct { uint8_t *data; uint64_t size, pos, cap; } Buffer;
static int64_t buf_write(const clap_ostream_t *s, const void *p, uint64_t n) {
   Buffer *b = s->ctx;
   if (b->size + n > b->cap) { b->cap = 2 * (b->size + n); b->data = realloc(b->data, b->cap); }
   memcpy(b->data + b->size, p, n);
   b->size += n;
   return (int64_t)n;
}
static int64_t buf_read(const clap_istream_t *s, void *p, uint64_t n) { Buffer *b = s->ctx; if (n > b->size - b->pos) n = b->size - b->pos; memcpy(p, b->data + b->pos, n); b->pos += n; return (int64_t)n; }

static const clap_plugin_t *create(double rate) {
   const clap_plugin_t *p = factory->create_plugin(factory, &host, "works.reconstruction.monoextra");
   CHECK(p && p->init(p) && p->activate(p, rate, 1, 4096), "create");
   return p;
}
static void done(const clap_plugin_t *p) { p->deactivate(p); p->destroy(p); }
static void set(const clap_plugin_t *p, int id, double v) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)id, NULL, -1, -1, -1, -1, v};
   params->flush(p, &ev.api, NULL);
   if (callbacks) { callbacks = 0; p->on_main_thread(p); }
}
static double get(const clap_plugin_t *p, int id) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   double v = -1;
   CHECK(params->get_value(p, (clap_id)id, &v), "get %d", id);
   return v;
}
/* FRAMES frames: a note on `channel` from frame 64 (none for key -1), noise at the input if asked. out: six channels, A-F. */
static float out[6][FRAMES];
static int playing;   /* the transport runs, from beat 0 at each render */
static int vol_locks;   /* load_notes locks VOL at 10 on step 1 and at 120 on step 4 */
static void render(const clap_plugin_t *p, int channel, int key, int noise) {
   static float in[2][FRAMES];
   uint32_t seed = 7;
   for (int i = 0; i < FRAMES; ++i)
      for (int c = 0; c < 2; ++c) { seed = seed * 1664525u + 1013904223u; in[c][i] = noise ? (float)((int32_t)(seed >> 8) - 0x800000) / 0x2000000 : 0; }
   for (int done_ = 0; done_ < FRAMES; done_ += 64) {
      float *o[3][2] = {{out[0] + done_, out[1] + done_}, {out[2] + done_, out[3] + done_}, {out[4] + done_, out[5] + done_}}, *i2[2] = {in[0] + done_, in[1] + done_};
      clap_audio_buffer_t ob[3], ib;
      memset(ob, 0, sizeof ob);
      memset(&ib, 0, sizeof ib);
      for (int b = 0; b < 3; ++b) { ob[b].data32 = o[b]; ob[b].channel_count = 2; }
      ib.data32 = i2;
      ib.channel_count = 2;
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if (key >= 0 && done_ == 64)
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, (int16_t)channel, (int16_t)key, 1.0};
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = FRAMES - done_ < 64 ? (uint32_t)(FRAMES - done_) : 64;
      pr.steady_time = -1;
      clap_event_transport_t tr;
      memset(&tr, 0, sizeof tr);
      tr.tempo = 120;
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO | CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
      tr.song_pos_beats = (clap_beattime)llround(done_ * (120 / 60.0 / 44100.0) * CLAP_BEATTIME_FACTOR);
      if (playing) pr.transport = &tr;
      pr.audio_outputs = ob;
      pr.audio_outputs_count = 3;
      pr.audio_inputs = &ib;
      pr.audio_inputs_count = 1;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   for (int c = 0; c < 6; ++c)
      for (int i = 0; i < FRAMES; ++i) CHECK(isfinite(out[c][i]) && fabsf(out[c][i]) <= 1.0f, "output %c at %d", 'A' + c, i);
}
static void note_now(const clap_plugin_t *p, int channel, int key, int on);
static void note_off(const clap_plugin_t *p, int channel, int key) { note_now(p, channel, key, 0); }
static void note_now(const clap_plugin_t *p, int channel, int key, int on) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   clap_audio_buffer_t ob[3];
   memset(ob, 0, sizeof ob);
   for (int b = 0; b < 3; ++b) { ob[b].data32 = o; ob[b].channel_count = 2; }
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF, 0}, -1, 0, (int16_t)channel, (int16_t)key, on ? 1.0 : 0};
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 64;
   pr.steady_time = -1;
   pr.audio_outputs = ob;
   pr.audio_outputs_count = 3;
   pr.in_events = &ev.api;
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
}
/* How many periods the sound has in the render: upward zero crossings of its running mean over 64 frames, which leaves
 * the fundamental of a note around C4. */
static int periods(int c) {
   double sum = 0, last = 0;
   int n = 0;
   for (int i = 0; i < FRAMES; ++i) {
      sum += out[c][i] - (i >= 64 ? out[c][i - 64] : 0);
      if (i >= 64 && last <= 0 && sum > 0) ++n;
      last = sum;
   }
   return n;
}
static double energy(int c, int from, int to) { double s = 0; for (int i = from; i < to; ++i) s += (double)out[c][i] * out[c][i]; return s; }
/* How many notes begin in the render: blocks of 256 frames at least eight times as loud as the one before. */
static int bursts(int c) {
   int n = 0;
   double last = 1;
   for (int i = 0; i + 256 <= FRAMES; i += 256) {
      const double e = energy(c, i, i + 256);
      if (e > 8 * last && e > 1e-4) ++n;
      last = e;
   }
   return n;
}
/* A MIDI message: 64 frames with it at their start. */
static void midi_now(const clap_plugin_t *p, int status, int a, int b) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   clap_audio_buffer_t ob[3];
   memset(ob, 0, sizeof ob);
   for (int i = 0; i < 3; ++i) { ob[i].data32 = o; ob[i].channel_count = 2; }
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   ev.v[ev.n++].m = (clap_event_midi_t){{sizeof ev.v[0].m, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0}, 0, {(uint8_t)status, (uint8_t)a, (uint8_t)b}};
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 64;
   pr.steady_time = -1;
   pr.audio_outputs = ob;
   pr.audio_outputs_count = 3;
   pr.in_events = &ev.api;
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
}
/* A SysEx message in, and what comes out for it: the message goes to the main thread, the answer out with the next block. */
static uint8_t answer[MX_MESSAGE(MX_PATTERN_SIZE)];
static int answered;
static bool out_push(const clap_output_events_t *o, const clap_event_header_t *h) {
   (void)o;
   if (h->type != CLAP_EVENT_MIDI_SYSEX) return true;
   const clap_event_midi_sysex_t *e = (const void *)h;
   CHECK(e->size <= sizeof answer && !answered, "one answer, of a dump's size: %u", e->size);
   memcpy(answer, e->buffer, e->size);
   answered = (int)e->size;
   return true;
}
static int sysex(const clap_plugin_t *p, const uint8_t *msg, int n) {
   static float l[64], r[64];
   float *o[2] = {l, r};
   answered = 0;
   for (int pass = 0; pass < 2; ++pass) {
      clap_audio_buffer_t ob[3];
      memset(ob, 0, sizeof ob);
      for (int i = 0; i < 3; ++i) { ob[i].data32 = o; ob[i].channel_count = 2; }
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if (!pass) ev.v[ev.n++].x = (clap_event_midi_sysex_t){{sizeof ev.v[0].x, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI_SYSEX, 0}, 0, msg, (uint32_t)n};
      const clap_output_events_t oe = {NULL, out_push};
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = 64;
      pr.steady_time = -1;
      pr.audio_outputs = ob;
      pr.audio_outputs_count = 3;
      pr.in_events = &ev.api;
      pr.out_events = &oe;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
      if (callbacks) { callbacks = 0; p->on_main_thread(p); }
   }
   return answered;
}
static int command(const clap_plugin_t *p, int id, int kit) {
   const uint8_t msg[9] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, (uint8_t)id, (uint8_t)kit, 0xf7};
   return sysex(p, msg, 9);
}
/* Kit `kit` of the memory, asked for: its 0x2ba bytes. */
static void kit_of(const clap_plugin_t *p, int kit, uint8_t *image) {
   int version, number;
   const int n = command(p, MX_KIT_ASK, kit);
   CHECK(n > 15 && mx_open(answer, n, &version, &number, image, MX_KIT_SIZE) == MX_KIT_SIZE && version == MX_KIT_VERSION && number == kit, "kit %d asked for: %d bytes", kit, n);
}
static void kit_send(const clap_plugin_t *p, int kit, const uint8_t *image) {
   static uint8_t msg[MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
   sysex(p, msg, mx_dump(MX_KIT, MX_KIT_VERSION, kit, image, MX_KIT_SIZE, msg, runs));
}
/* The same for pattern `k`: its 0x1978 bytes. */
static void pat_of(const clap_plugin_t *p, int k, uint8_t *image) {
   int version, number;
   const int n = command(p, MX_PATTERN_ASK, k);
   CHECK(n > 15 && mx_open(answer, n, &version, &number, image, MX_PATTERN_SIZE) == MX_PATTERN_SIZE && version == MX_PATTERN_VERSION && number == k, "pattern %d asked for: %d bytes", k, n);
}
static int pat_make(int k, int version, const uint8_t *image, uint8_t *msg) {
   static uint8_t runs[2 * MX_PATTERN_SIZE];
   return mx_dump(MX_PATTERN, version, k, image, MX_PATTERN_SIZE, msg, runs);
}
static void pat_send(const clap_plugin_t *p, int k, const uint8_t *image) {
   static uint8_t msg[MX_MESSAGE(MX_PATTERN_SIZE)];
   sysex(p, msg, pat_make(k, MX_PATTERN_VERSION, image, msg));
}
static double tail(int c) { double s = 0; for (int i = FRAMES - 2000; i < FRAMES; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / 2000); }
/* the note's start: the 4000 frames from its note-on; and how often the sound crosses zero there */
static double head(int c) { double s = 0; for (int i = 64; i < 4064; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / 4000); }
static int crossings(int c) { int n = 0; for (int i = 65; i < 4064; ++i) n += (out[c][i] < 0) != (out[c][i - 1] < 0); return n; }
static double rms(int c) { double s = 0; for (int i = 0; i < FRAMES; ++i) s += (double)out[c][i] * out[c][i]; return sqrt(s / FRAMES); }
/* which of the six outputs carry sound, a bit each */
static int loud(void) { int m = 0; for (int c = 0; c < 6; ++c) m |= (rms(c) > 1e-4) << c; return m; }
/* Track 1 gets pattern A01 with the length given: its state replaced by a version 11 one. slide < 0: `note` on every
 * step. Else `note` on step 1 and, on step 3, the pitch `slide` alone, with no trig. */
static void load_notes(const clap_plugin_t *p, int length, int note, int slide) {
   const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
   enum { P11 = 5 * 8 + 2 + 64 * (1 + 5 + 56), SIZE = 8 + 8 * NPARAM + 5 + P11 };
   Buffer a = {0};
   clap_ostream_t os = {&a, buf_write};
   CHECK(state->save(p, &os), "save");
   const uint64_t at = HEAD, len = a.data[at] | (uint64_t)a.data[at + 1] << 8 | (uint64_t)a.data[at + 2] << 16 | (uint64_t)a.data[at + 3] << 24;
   Buffer b = {calloc(1, a.size - len + SIZE), a.size - len + SIZE, 0, a.size - len + SIZE};
   memcpy(b.data, a.data, at);
   uint8_t *t = b.data + at + 4, *q = t + 8 + 8 * NPARAM + 5;
   for (int i = 0; i < 4; ++i) b.data[at + i] = (uint8_t)((uint32_t)SIZE >> (8 * i));
   memcpy(t, a.data + at + 4, 4);
   t[7] = 11;
   for (int i = 0; i < NPARAM; ++i) { const double v = get(p, T(0, i)); memcpy(t + 8 + 8 * i, &v, 8); }
   q[-2] = 1;   /* one pattern, A01 */
   for (int k = 0; k < 5; ++k) if (k != 3) q[8 * k] = slide < 0 ? 0xff : 1, q[8 * k + 1] = slide < 0 ? 0xff : 0;   /* AMP, FILT, LFO and the trig itself */
   if (slide >= 0) q[8 * 4] |= 4;   /* step 3: a trigless trig */
   q[40] = (uint8_t)length;
   memset(q + 42, 0xff, 64 * 6 + 64 * 56);
   memset(q + 42, note, 16);
   if (slide >= 0) { memset(q + 43, 0xff, 15); q[42 + 2] = (uint8_t)slide; }
   if (vol_locks) { q[42 + 64 * 6 + 0 * 56 + 13] = 10; q[42 + 64 * 6 + 3 * 56 + 13] = 120; }
   memcpy(t + SIZE, a.data + at + 4 + len, a.size - at - 4 - len);
   clap_istream_t is = {&b, buf_read};
   CHECK(state->load(p, &is), "load a pattern into track 1");
   free(a.data);
   free(b.data);
}
/* The length of track 2's pattern A01, from its state: 78 parameters, eight trig bytes, then the length. */
static void load_pattern(const clap_plugin_t *p, int length) { load_notes(p, length, 60, -1); }
static int length_of_track_2(const clap_plugin_t *p) {
   const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
   Buffer a = {0};
   clap_ostream_t os = {&a, buf_write};
   CHECK(state->save(p, &os), "save");
   uint64_t at = HEAD;
   at += 4 + (a.data[at] | (uint64_t)a.data[at + 1] << 8 | (uint64_t)a.data[at + 2] << 16 | (uint64_t)a.data[at + 3] << 24);
   CHECK(a.data[at + 4 + 7] < 9, "track 2's state is the short one: version %d", a.data[at + 4 + 7]);
   const int length = a.data[at + 4 + 8 + 8 * 78 + 8];
   free(a.data);
   return length;
}
static void info(const clap_plugin_t *p, int id, clap_param_info_t *pi) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   for (uint32_t i = 0; i < params->count(p); ++i) { CHECK(params->get_info(p, i, pi), "info %u", i); if ((int)pi->id == id) return; }
   CHECK(0, "no parameter %d", id);
}

/* A settled THRU receives an impulse, then a tone with a filter trigger or a level edit.
 * Re-render after a partial block so a stale ADC, control or output block will show up. */
enum { IMPULSE = 4096 };
static void timing_render(const clap_plugin_t *p, int t, int size, int event, bool edit) {
   static float in[FRAMES];
   in[IMPULSE] = 0.15f;
   for (int i = IMPULSE + 1024; i < FRAMES; ++i) in[i] = (float)(0.1 * sin(0.13 * i));
   set(p, T(t, LEVEL), 127);
   p->reset(p);
   for (int pos = 0; pos < FRAMES; pos += size) {
      const int n = FRAMES - pos < size ? FRAMES - pos : size;
      float *src[2] = {in + pos, in + pos}, *dst[2] = {out[0] + pos, out[1] + pos};
      clap_audio_buffer_t ib = {.data32 = src, .channel_count = 2}, ob = {.data32 = dst, .channel_count = 2};
      Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
      ev.api.ctx = &ev;
      if ((!pos && (edit || event < 0)) || (pos <= event && event < pos + n)) {
         const uint32_t when = pos ? (uint32_t)(event - pos) : 0;
         if (pos && edit)
            ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, when, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0},
               (clap_id)T(t, LEVEL), NULL, -1, -1, -1, -1, 16};
         else
            ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, when, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0},
               -1, 0, (int16_t)t, 60, 1.0};
      }
      clap_process_t pr = {.steady_time = -1, .frames_count = (uint32_t)n, .audio_inputs = &ib, .audio_inputs_count = 1,
                           .audio_outputs = &ob, .audio_outputs_count = 1, .in_events = &ev.api};
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "timing process");
   }
}

static void timing_test(int rate, int latency, int t, int transfer, bool mono) {
   const clap_plugin_t *p = create(rate);
   const clap_plugin_latency_t *lat = p->get_extension(p, CLAP_EXT_LATENCY);
   set(p, OWN + AUTO, 0);
   set(p, O(t, MACHINE), THRU);
   set(p, O(t, INPUT), 3);
   set(p, O(t, OUT_AB), 1);
   if (mono) set(p, OWN + ROUTING, 2);
   set(p, T(t, AMP_DEC), 127);
   set(p, T(t, AMP_REL), 127);
   CHECK(lat && lat->get(p) == (uint32_t)latency, "%d Hz latency, track %d", rate, t + 1);
   /* Control blocks start at 16 + 48*k. The last sample belongs to that block. */
   const int edge = (int)floor((16 + 48 * 128 + 15) * (rate / 44100.0));
   timing_render(p, t, 127, -1, false);
   int peak = 0;
   for (int i = 1; i < 512; ++i)
      if (fabsf(out[0][IMPULSE + i]) > fabsf(out[0][IMPULSE + peak])) peak = i;
   /* The neutral filter peaks about eight native samples into the signal. */
   const double expected = latency + (8 + transfer - 32) * rate / 44100.0;
   CHECK(fabsf(out[0][IMPULSE + peak]) > 0.001f && fabs(peak - expected) <= 1,
         "%d Hz track %d impulse at %d, expected %.2f", rate, t + 1, peak, expected);
   if (!t && !mono) {
      static float ref[FRAMES];
      set(p, T(t, 16), 51);   /* a note sweeps a resonant filter */
      set(p, T(t, 17), 51);
      set(p, T(t, 19), 110);
      set(p, T(t, 22), 0);
      set(p, T(t, 21), 53);
      set(p, T(t, 23), 127);
      for (int edit = 0; edit <= 1; ++edit) {
         timing_render(p, t, 127, edge, edit);
         memcpy(ref, out[0], sizeof ref);
         timing_render(p, t, 512, edge - 1, edit);
         CHECK(!memcmp(ref, out[0], sizeof ref), "%d Hz: same tick, different output (edit %d)", rate, edit);
         timing_render(p, t, 32, edge + 1, edit);
         CHECK(memcmp(ref, out[0], sizeof ref), "%d Hz: next tick, unchanged output (edit %d)", rate, edit);
      }
   }
   done(p);
}

int main(int argc, char **argv) {
   CHECK(argc > 1, "usage: super_test bundle");
   char path[4096];
   snprintf(path, sizeof path, "%s/Contents/MacOS/Mono Extra", argv[1]);
   void *lib = dlopen(path, RTLD_NOW);
   CHECK(lib, "dlopen: %s", dlerror());
   const clap_plugin_entry_t *entry = dlsym(lib, "clap_entry");
   CHECK(entry && entry->init(argv[1]), "entry");
   factory = entry->get_factory("works.reconstruction.monoextra.tracks");
   listed = entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
   CHECK(factory && factory->get_plugin_count(factory) == 23, "twenty-two single tracks and SUPER");

   {  /* parameters */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      const uint32_t n = params->count(p);
      CHECK(n == TRACKS * NPARAM + OWNED, "%u parameters", n);
      static clap_id seen[TRACKS * NPARAM + OWNED];
      for (uint32_t i = 0; i < n; ++i) {
         clap_param_info_t pi;
         CHECK(params->get_info(p, i, &pi), "info %u", i);
         for (uint32_t j = 0; j < i; ++j) CHECK(seen[j] != pi.id, "id %u twice", pi.id);
         seen[i] = pi.id;
         double v;
         CHECK(params->get_value(p, pi.id, &v) && v == pi.default_value && v >= pi.min_value && v <= pi.max_value, "default of %s", pi.name);
         if (pi.id < OWN) CHECK(pi.name[0] == '1' + (char)(pi.id / STRIDE) && pi.name[1] == ' ', "track in the name: %s", pi.name);
         else CHECK(pi.flags & CLAP_PARAM_IS_AUTOMATABLE, "%s is not automatable: Bitwig would not list it", pi.name);
         if (pi.id >= OWN) for (int k = 0; k <= (int)pi.max_value; ++k) {   /* its own: every value's text reads back */
            char text[64];
            double back = -1;
            CHECK(params->value_to_text(p, pi.id, k, text, sizeof text) && params->text_to_value(p, pi.id, text, &back) && back == k, "%s at %d: %s", pi.name, k, text);
         }
      }
      clap_param_info_t pi;
      info(p, T(2, 0), &pi);
      CHECK(!strcmp(pi.name, "3 PCH2") && !strcmp(pi.module, "TRACK 3/SYN"), "track 3's first knob: %s in %s", pi.name, pi.module);
      const clap_plugin_remote_controls_t *remote = p->get_extension(p, CLAP_EXT_REMOTE_CONTROLS);
      CHECK(remote && remote->count(p) == TRACKS * 8, "remote pages");
      for (uint32_t i = 0; i < remote->count(p); ++i) {   /* a page holds its own track's parameters, and none that is hidden */
         clap_remote_controls_page_t page;
         CHECK(remote->get(p, i, &page), "page %u", i);
         for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k) {
            if (page.param_ids[k] == CLAP_INVALID_ID) continue;
            info(p, (int)page.param_ids[k], &pi);
            CHECK(page.param_ids[k] / STRIDE == i / 8 && !(pi.flags & CLAP_PARAM_IS_HIDDEN), "page %u holds %s", i, pi.name);
         }
      }
      const clap_plugin_audio_ports_t *ports = p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
      CHECK(ports->count(p, true) == 1 && ports->count(p, false) == 3, "ports");
      done(p);
   }
   {  /* Setup controls keep their raw values and accept useful units from a host. */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      char t[CLAP_NAME_SIZE];
      double v = -1;
      CHECK(pa->value_to_text(p, OWN + SPLIT_KEY, 60, t, sizeof t) && !strcmp(t, "60 (C4)"), "split: %s", t);
      CHECK(pa->text_to_value(p, OWN + SPLIT_KEY, "C#4", &v) && v == 61, "split typed: %g", v);
      CHECK(pa->value_to_text(p, OWN + MENV_ATK, 0, t, sizeof t) && !strcmp(t, "0 (0.73 ms)"), "attack: %s", t);
      CHECK(pa->value_to_text(p, OWN + MENV_SUS, 64, t, sizeof t) && !strcmp(t, "64 (−24.1 dB)"), "sustain: %s", t);
      CHECK(pa->text_to_value(p, OWN + MENV_SUS, "-24.1 dB", &v) && v == 64, "sustain typed: %g", v);
      CHECK(!pa->text_to_value(p, OWN + MENV_SUS, "12 dB", &v), "positive sustain became a raw value");
      CHECK(pa->text_to_value(p, OWN + ARP + 4, "3 oct", &v) && v == 2, "ARP range typed: %g", v);
      CHECK(pa->value_to_text(p, OWN + MENV_REL, 127, t, sizeof t) && !strcmp(t, "127 (holds)"), "release: %s", t);
      CHECK(pa->value_to_text(p, OWN + ARP + 1, 5, t, sizeof t) && !strcmp(t, "6 (1/16)"), "ARP SPD: %s", t);
      CHECK(pa->value_to_text(p, OWN + ARP + 5, 7, t, sizeof t) && !strcmp(t, "8 (1/2)"), "ARP LEN: %s", t);
      CHECK(pa->text_to_value(p, OWN + ARP + 1, "1/8", &v) && v == 11, "ARP SPD typed: %g", v);
      set(p, OWN + ARP + 1, 11);
      CHECK(pa->value_to_text(p, OWN + ARP + 5, 7, t, sizeof t) && !strcmp(t, "8 (1 bar)"), "ARP LEN at SPD 12: %s", t);
      CHECK(pa->text_to_value(p, OWN + ARP + 5, "1/2", &v) && v == 3, "ARP LEN typed: %g", v);
      CHECK(pa->value_to_text(p, OWN + JOY + 2, 127, t, sizeof t) && !strcmp(t, "+63 (+2.01 st)"), "JOY pitch: %s", t);
      set(p, OWN + JOY, 1);
      CHECK(pa->value_to_text(p, OWN + JOY + 2, 127, t, sizeof t) && !strcmp(t, "+63"), "JOY off pitch: %s", t);
      done(p);
   }
   {  /* a note's channel is its track; the outputs */
      for (int ch = 0; ch < 8; ++ch) {
         const clap_plugin_t *p = create(44100);
         render(p, ch, 60, 0);
         CHECK(loud() == (ch <= TRACKS ? 3 : 0), "channel %d: outputs %x", ch + 1, loud());   /* 7 is MULTI TRIG's */
         done(p);
      }
      const clap_plugin_t *p = create(44100);
      set(p, O(0, OUT_AB), 0);
      set(p, O(0, OUT_CD), 1);
      render(p, 0, 60, 0);
      CHECK(loud() == 0xc, "track 1 on CD: outputs %x", loud());
      set(p, O(0, OUT_EF), 1);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x3c, "track 1 on CD and EF: outputs %x", loud());
      done(p);
      for (int t = 0; t < TRACKS; ++t) {
         p = create(44100);
         set(p, OWN + ROUTING, 2);
         render(p, t, 60, 0);
         CHECK(loud() == 1 << t, "6xMONO, track %d: outputs %x", t + 1, loud());
         done(p);
      }
   }
   {  /* the auto track channel; 6xMONO, so output n is track n */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + EDIT, 3);
      CHECK(get(p, OWN + AUTO) == 1, "the auto track channel is %g", get(p, OWN + AUTO));
      render(p, 0, 60, 0);
      CHECK(loud() == 1 << 3, "channel 1 with track 4 shown: outputs %x", loud());
      p->reset(p);
      render(p, 1, 60, 0);
      CHECK(loud() == 1 << 1, "channel 2 is track 2 still: outputs %x", loud());
      set(p, OWN + AUTO, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1, "off, channel 1 is track 1: outputs %x", loud());
      set(p, OWN + AUTO, 9);
      p->reset(p);
      render(p, 8, 60, 0);
      CHECK(loud() == 1 << 3, "the unit's channel 9: outputs %x", loud());
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1, "and channel 1 is track 1 then: outputs %x", loud());
      /* a held note, another track shown, the key let go: the note ends where it began */
      set(p, OWN + AUTO, 1);
      set(p, OWN + EDIT, 2);
      set(p, T(2, AMP_DEC), 127);
      set(p, T(2, AMP_REL), 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 1 << 2 && tail(2) > 1e-3, "a held note on track 3: outputs %x, its end %g", loud(), tail(2));
      set(p, OWN + EDIT, 4);
      render(p, 0, -1, 0);
      CHECK(tail(2) > 1e-3, "it holds while another track is shown: %g", tail(2));
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(2) < 1e-5, "its note-off reached it: %g", tail(2));
      done(p);
   }
   {  /* NEIBOR: the track before; tracks 4 and 1 hear track 3, as on the emulated unit; nothing hears track 6 */
      static const int pair[9][3] = {{0, 1, 1}, {1, 2, 1}, {2, 3, 1}, {3, 4, 1}, {4, 5, 1}, {2, 0, 1}, {5, 0, 0}, {5, 3, 0}, {5, 1, 0}};   /* source, effect, heard */
      for (int i = 0; i < 9; ++i) {
         const int from = pair[i][0], t = pair[i][1];
         const clap_plugin_t *p = create(44100);
         set(p, O(t, MACHINE), THRU);
         set(p, O(t, INPUT), 0);
         set(p, O(t, OUT_AB), 0);
         set(p, O(t, OUT_EF), 1);
         set(p, O(from, OUT_AB), 0);
         render(p, t, 60, 0);   /* an effect starts at its first note, as any machine */
         render(p, from, 60, 0);
         CHECK(loud() == (pair[i][2] ? 0x30 : 0), "NEIBOR on track %d, track %d playing: outputs %x", t + 1, from + 1, loud());
         done(p);
      }
      /* and when: track 3 reaches track 4 as late as its buses reach the outputs, two blocks after track 4 reaches 5 */
      int start[2];
      for (int i = 0; i < 2; ++i) {
         const clap_plugin_t *p = create(44100);
         set(p, O(3 + i, MACHINE), THRU);
         set(p, O(3 + i, INPUT), 0);
         set(p, O(2 + i, OUT_AB), 0);
         set(p, O(2 + i, MACHINE), PULS);   /* the same source both times */
         render(p, 3 + i, 60, 0);
         render(p, 2 + i, 60, 0);
         for (start[i] = 0; start[i] < FRAMES && fabsf(out[0][start[i]]) < 16 / 8388608.f; ++start[i]) {}   /* past an LSB of the envelope's start */
         done(p);
      }
      CHECK(start[0] == start[1] + 32 && start[0] < FRAMES, "track 3 into 4 starts at %d, track 4 into 5 at %d", start[0], start[1]);
   }
   {  /* the input through an FX machine: nothing before its first note, as the unit after power-on; then with no more notes */
      const clap_plugin_t *p = create(44100);
      set(p, O(4, MACHINE), THRU);
      set(p, O(4, OUT_AB), 0);
      set(p, O(4, OUT_CD), 1);
      render(p, 0, -1, 1);
      CHECK(loud() == 0, "no note yet: no machine runs, the input does not pass: outputs %x", loud());
      render(p, 4, 60, 0);
      render(p, 0, -1, 0);
      CHECK(loud() == 0, "trigged, no input: outputs %x", loud());
      render(p, 0, -1, 1);
      CHECK(loud() == 0xc, "the input on CD: outputs %x", loud());
      done(p);
   }
   {  /* MACHINE */
      const clap_plugin_t *p = create(44100);
      clap_param_info_t pi;
      set(p, T(0, 4), 99);
      set(p, T(0, AMP_DEC), 20);
      callbacks = info_rescans = 0;
      set(p, O(0, MACHINE), PULS);
      info(p, T(0, 4), &pi);
      CHECK(!strcmp(pi.name, "1 PW") && get(p, T(0, 4)) == 64 && pi.default_value == 64, "PULS on track 1: %s at %g", pi.name, get(p, T(0, 4)));
      CHECK(info_rescans == 1, "%d info rescans", info_rescans);
      CHECK(get(p, T(0, AMP_DEC)) == 64 && get(p, T(0, 16 + 1)) == 127 && get(p, T(0, 24 + 5)) == 28 && get(p, T(0, 32 + 5)) == 64,
            "the unit's assign puts AMP, FILT, EFX and the LFOs at their defaults: DEC %g", get(p, T(0, AMP_DEC)));
      set(p, T(0, LEVEL), 99);
      set(p, O(0, MACHINE), THRU);
      CHECK(get(p, T(0, LEVEL)) == 99, "and leaves the level: %g", get(p, T(0, LEVEL)));
      set(p, T(0, LEVEL), 127);
      CHECK(get(p, T(0, AMP_DEC)) == 127 && get(p, T(0, AMP_REL)) == 127, "an effect is held open");
      info(p, T(1, 4), &pi);
      CHECK(!strcmp(pi.name, "2 PW"), "track 2 is as it was: %s", pi.name);
      /* a parameter reaches its own track only */
      set(p, T(3, LEVEL), 17);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, LEVEL)) == (t == 3 ? 17 : 127), "LEVEL of track %d: %g", t + 1, get(p, T(t, LEVEL)));
      done(p);
   }
   {  /* state */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, O(1, MACHINE), THRU);
      set(p, O(1, INPUT), 0);
      set(p, O(1, OUT_CD), 1);
      set(p, O(5, MACHINE), SAW);
      set(p, T(5, 0), 90);
      set(p, T(0, LEVEL), 80);
      set(p, OWN + ROUTING, 1);
      set(p, OWN + MULTI_CH, 12);
      set(p, OWN + MULTI_MODE, 1);
      set(p, OWN + SPLIT_KEY, 48);
      set(p, OWN + SPLIT_TRACK, 2);
      set(p, OWN + MENV_ATK, 33);
      set(p, OWN + MENV_REL, 44);
      set(p, OWN + TRIG_POS + 3, 6);
      set(p, OWN + PORTA + 2, 0);
      set(p, OWN + LEGATO + TRACKS + 4, 0);
      set(p, OWN + MUTE + 4, 1);
      set(p, OWN + PAT_LINK, 0);
      set(p, T(3, NUMBER), 9);
      set(p, OWN + TR_TRACK + 2, 64 - 7);
      set(p, OWN + TR_SCALE + 2, 3);
      set(p, T(2, BEND), 5);
      set(p, OWN + JOY + JOY_PER * 2 + 14, 64 + 20);
      set(p, OWN + SWING, 17);
      set(p, OWN + ARP + ARP_PER * 2, 2);
      set(p, OWN + ARP + ARP_PER * 2 + 1, 11);
      set(p, OWN + ARP + ARP_PER * 2 + 6, 0);
      uint8_t kept[MX_KIT_SIZE], back[MX_KIT_SIZE];
      kit_of(p, 9, kept);
      memcpy(kept, "MINE", 5);
      kept[0x0b] = 33;
      kit_send(p, 9, kept);   /* a kit in the memory: the state keeps it */
      command(p, MX_SAVE_KIT, 127);
      static uint8_t pat[MX_PATTERN_SIZE], pat_back[MX_PATTERN_SIZE];
      pat_of(p, 7, pat);
      pat[XP_KIT] = 3;         /* a pattern received, with a kit of its own and something on a MIDI track: the state keeps both */
      pat[0xc0] = 0x5a;
      pat[XP_AMP + 8] = 0x11;
      pat_send(p, 7, pat);
      Buffer a = {0}, b = {0};
      clap_ostream_t os = {&a, buf_write};
      clap_istream_t is = {&a, buf_read};
      CHECK(state->save(p, &os) && a.size > 8 && !memcmp(a.data, "MTSU", 4), "save");
      CHECK(state->load(q, &is), "load");
      os.ctx = &b;
      CHECK(state->save(q, &os) && b.size == a.size && !memcmp(a.data, b.data, a.size), "the state loaded is the state saved");
      kit_of(q, 9, back);
      CHECK(!memcmp(kept, back, MX_KIT_SIZE), "the kit memory after the load");
      pat_of(q, 7, pat_back);
      CHECK(!memcmp(pat, pat_back, MX_PATTERN_SIZE), "the pattern received, its kit and its MIDI track after the load");
      kit_of(q, 127, back);
      CHECK(back[0x1c1 + 1] == 12 && back[0x11 + 72 * 5] == 90, "and the kit saved from the parameters: track 2's machine %d, track 6's UNIL %d", back[0x1c1 + 1], back[0x11 + 72 * 5]);
      clap_param_info_t pi;
      info(q, T(5, 0), &pi);
      CHECK(!strcmp(pi.name, "6 UNIL") && get(q, T(5, 0)) == 90 && get(q, O(1, INPUT)) == 0, "track 6 after the load: %s", pi.name);
      CHECK(get(q, OWN + MULTI_CH) == 12 && get(q, OWN + MULTI_MODE) == 1 && get(q, OWN + SPLIT_KEY) == 48 && get(q, OWN + SPLIT_TRACK) == 2
            && get(q, OWN + MENV_ATK) == 33 && get(q, OWN + MENV_REL) == 44 && get(q, OWN + TRIG_POS + 3) == 6, "MULTI TRIG and TRIG POS after the load");
      CHECK(get(q, OWN + PORTA + 2) == 0 && get(q, OWN + PORTA + 3) == 1 && get(q, OWN + LEGATO + TRACKS + 4) == 0 && get(q, OWN + LEGATO + 4) == 1, "KIT > TRIG after the load");
      CHECK(get(q, OWN + MUTE + 4) == 1 && get(q, OWN + MUTE + 3) == 0, "the mutes after the load");
      CHECK(get(q, OWN + TR_TRACK + 2) == 64 - 7 && get(q, OWN + TR_SCALE + 2) == 3 && get(q, OWN + TR_KEY + 2) == 0, "TRANSPOSE after the load");
      CHECK(get(q, OWN + JOY + JOY_PER * 2 + 1) == 5 && get(q, T(2, BEND)) == 5 && get(q, OWN + JOY + JOY_PER * 2 + 14) == 64 + 20, "the joystick's rows after the load");
      set(q, OWN + SPLIT_KEY, 48);   /* a flush: the parameters show what the pattern holds */
      CHECK(get(q, OWN + TR_TRACK + 2) == 64 - 7 && get(q, OWN + TR_SCALE + 2) == 3, "the pattern's own TRANSPOSE after the load: %g", get(q, OWN + TR_TRACK + 2));
      CHECK(get(q, OWN + SWING) == 17, "the pattern's swing after the load: %g", get(q, OWN + SWING));
      CHECK(get(q, OWN + ARP + ARP_PER * 2) == 2 && get(q, OWN + ARP + ARP_PER * 2 + 1) == 11 && get(q, OWN + ARP + ARP_PER * 2 + 6) == 0 && get(q, OWN + ARP + ARP_PER * 3 + 1) == 5,
            "the pattern's arpeggiators after the load: %g %g", get(q, OWN + ARP + ARP_PER * 2), get(q, OWN + ARP + ARP_PER * 2 + 1));
      static float first[6][FRAMES];
      p->reset(p);   /* the kits went in and out through blocks of sound, more on one than on the other */
      q->reset(q);
      render(p, 1, 60, 0);   /* the effect's first note starts it */
      render(p, 0, 60, 0);
      memcpy(first, out, sizeof first);
      CHECK(loud() == 0xf, "track 1 on AB, through track 2's THRU on AB and CD: outputs %x", loud());
      render(q, 1, 60, 0);
      render(q, 0, 60, 0);
      CHECK(!memcmp(first, out, sizeof first), "the loaded one sounds as the saved one");
      /* refused: cut short, one byte more, another magic, a track's own state, a kit of fewer bytes than a kit has */
      for (int k = 0; k < 5; ++k) {
         Buffer bad = {malloc(a.size + 1), a.size, 0, a.size + 1};
         memcpy(bad.data, a.data, a.size);
         if (k == 0) bad.size -= 5;
         if (k == 1) bad.data[bad.size++] = 0;
         if (k == 2) bad.data[3] = 'X';
         if (k == 3) bad.data[HEAD + 4] ^= 1;   /* track 1's state under another machine's name */
         if (k == 4) {   /* the kit memory: the image the parameters came from, cut to 100 bytes and packed again */
            uint64_t at = HEAD;
            uint8_t runs[2 * MX_KIT_SIZE];
            for (int t = 0; t < TRACKS; ++t) at += 4 + (a.data[at] | (uint64_t)a.data[at + 1] << 8 | (uint64_t)a.data[at + 2] << 16 | (uint64_t)a.data[at + 3] << 24);
            const int n = mx_pack(kept, 100, bad.data + at + 4, runs);
            bad.data[at + 1] = 0;   /* and no kit behind it */
            bad.data[at + 2] = (uint8_t)n;
            bad.data[at + 3] = (uint8_t)(n >> 8);
            bad.size = at + 4 + (uint64_t)n;
         }
         is.ctx = &bad;
         CHECK(!state->load(q, &is), "bad state %d taken", k);
         free(bad.data);
      }
      {  /* older states: Mono Track 0.24.0's (version 1) ends before AUTO TRACK CH, Mono Super 0.1.0's (version 2) with it,
            0.2.0's and 0.3.0's (version 3) before KIT > TRIG, 0.4.0's (version 4) before the mutes. What they lack: the
            channels off, as they played, the rest as a new kit. */
         uint64_t tracks = HEAD;   /* where the six tracks' states end: the kit memory comes behind them from version 12 */
         for (int t = 0; t < TRACKS; ++t) tracks += 4 + (a.data[tracks] | (uint64_t)a.data[tracks + 1] << 8 | (uint64_t)a.data[tracks + 2] << 16 | (uint64_t)a.data[tracks + 3] << 24);
         CHECK(tracks < a.size, "the kit memory behind the tracks");
         for (int version = 1; version <= 11; ++version) {
            const uint64_t cut = 8 + 8 * (uint64_t)(version == 1 ? AUTO : version == 2 ? MULTI_CH : version == 3 ? PORTA : version == 4 ? MUTE : version == 5 ? PAT_BANK : version == 6 ? TR : version == 7 ? JOY : version == 8 ? SWING : version <= 10 ? ARP : OWNED);
            /* from version 7 the patterns' settings come behind the parameters: a record's size in one byte, then 128 records of
               19 bytes (versions 7 and 8), 68 (9) or 116 (10), each the start of today's */
            const uint64_t wide = version >= 11, record = version < 7 ? 0 : version < 9 ? 19 : version == 9 ? 68 : version == 10 ? 116 : SCENE, block = record ? 1 + wide + 128 * record : 0;
            Buffer old = {malloc(a.size), cut + block + tracks - HEAD, 0, a.size};
            memcpy(old.data, a.data, cut);
            if (record) { old.data[cut] = (uint8_t)record; if (wide) old.data[cut + 1] = (uint8_t)(record >> 8); }
            for (int k = 0; k < 128 && record; ++k) memcpy(old.data + cut + 1 + wide + record * k, a.data + 8 + 8 * OWNED + 2 + SCENE * k, record);
            memcpy(old.data + cut + block, a.data + HEAD, tracks - HEAD);
            old.data[7] = (uint8_t)version;
            is.ctx = &old;
            CHECK(state->load(q, &is) && get(q, OWN + AUTO) == (version == 1 ? 0 : 1) && get(q, OWN + ROUTING) == 1, "version %d: auto track channel %g", version, get(q, OWN + AUTO));
            if (version < 3) CHECK(get(q, OWN + MULTI_CH) == 0 && get(q, OWN + MULTI_MODE) == 0 && get(q, OWN + SPLIT_KEY) == 60 && get(q, OWN + MENV_SUS) == 127
                  && get(q, OWN + TRIG_POS + 3) == 0 && get(q, OWN + POLY) == 0, "version %d: MULTI TRIG CH %g", version, get(q, OWN + MULTI_CH));
            else CHECK(get(q, OWN + MULTI_CH) == 12 && get(q, OWN + TRIG_POS + 3) == 6, "version %d keeps MULTI TRIG and TRIG POS", version);
            if (version < 4) CHECK(get(q, OWN + PORTA + 2) == 1 && get(q, OWN + LEGATO + TRACKS + 4) == 1, "version %d: KIT > TRIG as a new kit's", version);
            else CHECK(get(q, OWN + PORTA + 2) == 0 && get(q, OWN + LEGATO + TRACKS + 4) == 0, "version 4 keeps KIT > TRIG");
            CHECK(get(q, OWN + MUTE + 4) == (version >= 5), "version %d: the mutes", version);
            CHECK(get(q, OWN + PAT_LINK) == 0 && get(q, T(3, NUMBER)) == 9 && get(q, T(2, NUMBER)) == 0, "version %d: each track's pattern its own, as it played", version);
            if (version < 7) CHECK(get(q, OWN + TR_TRACK + 2) == 64 && get(q, OWN + TR_SCALE + 2) == 0, "version %d: no transpose", version);
            else CHECK(get(q, OWN + TR_TRACK + 2) == 64 - 7 && get(q, OWN + TR_SCALE + 2) == 3, "version %d keeps TRANSPOSE", version);
            if (version < 8) CHECK(get(q, OWN + JOY + JOY_PER * 2 + 1) == 5 && get(q, OWN + JOY + 1) == 1 && get(q, OWN + JOY + JOY_PER * 2 + 14) == 64 && get(q, OWN + JOY + JOY_PER * 2 + 20) == 64
                  && get(q, OWN + JOY + JOY_PER * 2 + 2) == 127 && get(q, OWN + JOY + JOY_PER * 2 + 24) == 1,
                  "version %d: the bend with the track's BEND as its range, the controllers moving nothing: %g %g", version, get(q, OWN + JOY + JOY_PER * 2 + 1), get(q, OWN + JOY + JOY_PER * 2 + 14));
            else CHECK(get(q, OWN + JOY + JOY_PER * 2 + 14) == 64 + 20, "version 8 keeps the joystick's rows");
            set(q, OWN + SPLIT_KEY, 48);
            CHECK(get(q, OWN + SWING) == (version >= 9 ? 17 : 0), "version %d: swing: %g", version, get(q, OWN + SWING));
            if (version < 11) CHECK(get(q, OWN + ARP + ARP_PER * 2) == 0 && get(q, OWN + ARP + ARP_PER * 2 + 1) == 5 && get(q, OWN + ARP + ARP_PER * 2 + 6) == 1, "version %d: no arpeggiator", version);
            else CHECK(get(q, OWN + ARP + ARP_PER * 2) == 2 && get(q, OWN + ARP + ARP_PER * 2 + 1) == 11, "version 11 keeps the arpeggiators");
            uint8_t none[MX_KIT_SIZE];
            kit_of(q, 9, none);
            CHECK(none[0] == 0xff && none[0x0b] == 90, "version %d: no kit in the memory", version);
            free(old.data);
         }
         {  /* version 12 (0.12.0) ends with the kit memory: no pattern names a kit */
            uint64_t kits = tracks + 2;
            for (int j = -1, count = a.data[tracks + 1]; j < count; ++j) kits += (j >= 0) + 2 + (a.data[kits + (j >= 0)] | (uint64_t)a.data[kits + (j >= 0) + 1] << 8);
            Buffer old = {malloc(a.size), kits, 0, a.size};
            memcpy(old.data, a.data, kits);
            old.data[7] = 12;
            is.ctx = &old;
            CHECK(state->load(q, &is), "version 12");
            kit_of(q, 9, back);
            pat_of(q, 7, pat_back);
            CHECK(!memcmp(kept, back, MX_KIT_SIZE) && pat_back[XP_KIT] == 127 && pat_back[0xc0] == 0 && pat_back[XP_AMP + 8] == 0x11,   /* its dump names the kit being played */
                  "version 12 keeps the kits and the tracks' patterns; no pattern has a kit or an image: %d %d", pat_back[XP_KIT], pat_back[0xc0]);
            free(old.data);
         }
         a.pos = 0;
         is.ctx = &a;
         CHECK(state->load(q, &is) && get(q, OWN + AUTO) == 1 && get(q, OWN + MULTI_CH) == 12, "and this version's again");
      }
      Buffer still = {0};
      os.ctx = &still;
      CHECK(state->save(q, &os) && still.size == a.size && !memcmp(still.data, a.data, a.size), "a refused state changes nothing");
      const clap_plugin_t *one = factory->create_plugin(factory, &host, "works.reconstruction.monoextra.saw");
      CHECK(one && one->init(one), "a single track");
      const clap_plugin_state_t *one_state = one->get_extension(one, CLAP_EXT_STATE);
      a.pos = 0;
      is.ctx = &a;
      CHECK(!one_state->load(one, &is), "a single track took SUPER's state");
      Buffer single = {0};
      os.ctx = &single;
      is.ctx = &single;
      CHECK(one_state->save(one, &os) && !state->load(q, &is), "SUPER took a single track's state");
      one->destroy(one);
      free(a.data); free(b.data); free(still.data); free(single.data);
      done(p);
      done(q);
   }
   {  /* MULTI TRIG; 6xMONO, so output n is track n */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      CHECK(get(p, OWN + MULTI_CH) == 7, "MULTI TRIG's channel is %g", get(p, OWN + MULTI_CH));
      render(p, 6, 60, 0);
      CHECK(loud() == 0x3f, "ALL TRK: outputs %x", loud());
      set(p, OWN + MULTI_MODE, 1);
      p->reset(p);
      render(p, 6, 59, 0);
      CHECK(loud() == 0x07, "SPLIT KEY, below the key: outputs %x", loud());
      p->reset(p);
      render(p, 6, 60, 0);
      CHECK(loud() == 0x38, "SPLIT KEY, from the key up: outputs %x", loud());
      set(p, OWN + SPLIT_TRACK, 0);
      set(p, OWN + SPLIT_KEY, 72);
      p->reset(p);
      render(p, 6, 71, 0);
      CHECK(loud() == 0, "all tracks above a higher key: outputs %x", loud());
      set(p, OWN + MULTI_CH, 0);
      set(p, OWN + MULTI_MODE, 0);
      p->reset(p);
      render(p, 6, 60, 0);
      CHECK(loud() == 0, "MULTI TRIG off: outputs %x", loud());
      done(p);
   }
   {  /* MULTI ENV: over every track, and only notes on MULTI TRIG's channel move it */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 127); }
      render(p, 6, 60, 0);
      const double full = tail(0), full4 = tail(3);
      CHECK(full > 1e-3 && full4 > 1e-3, "held notes on tracks 1 and 4: %g %g", full, full4);
      note_off(p, 6, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) > 0.5 * full, "REL 127 on both envelopes holds: %g of %g", tail(0), full);
      set(p, OWN + MENV_REL, 30);
      p->reset(p);
      render(p, 6, 60, 0);
      note_off(p, 6, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) < 0.01 * full && tail(3) < 0.01 * full4, "MULTI ENV's release ends tracks 1 and 4: %g %g", tail(0), tail(3));
      render(p, 6, 60, 0);
      CHECK(tail(0) > 0.5 * full, "and a new note opens it again: %g", tail(0));
      set(p, OWN + MENV_ATK, 110);
      set(p, OWN + MENV_REL, 127);
      p->reset(p);
      render(p, 6, 60, 0);
      note_off(p, 6, 60);
      note_now(p, 6, 62, 1);
      CHECK(rms(0) > 1e-4, "a first note finds it open: %g", rms(0));
      set(p, OWN + MENV_REL, 0);
      p->reset(p);
      render(p, 6, 60, 0);
      note_off(p, 6, 60);
      render(p, 0, -1, 0);
      render(p, 6, 62, 0);
      CHECK(rms(0) < 0.2 * full, "after a release a slow attack rises from where it fell: %g of %g", rms(0), full);
      set(p, OWN + MENV_REL, 30);
      set(p, OWN + MENV_ATK, 0);
      set(p, OWN + AUTO, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) > 0.5 * full, "a note on the track's own channel leaves MULTI ENV alone: %g", tail(0));
      done(p);
   }
   {  /* TRIG POS: a track's notes go on to another, and on along the chain */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 0); }
      set(p, OWN + TRIG_POS + 0, 3);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x05, "track 1 on to track 3: outputs %x", loud());
      set(p, OWN + TRIG_POS + 2, 5);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x15 && tail(4) > 1e-3, "and on to track 5: outputs %x", loud());
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      CHECK(tail(0) < 1e-5 && tail(2) < 1e-5 && tail(4) < 1e-5, "the note-off goes on too: %g %g %g", tail(0), tail(2), tail(4));
      p->reset(p);
      render(p, 2, 60, 0);
      CHECK(loud() == 0x14, "track 3's own notes go on to track 5 alone: outputs %x", loud());
      set(p, OWN + TRIG_POS + 0, 1);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x01, "a track that points at itself points nowhere: outputs %x", loud());
      done(p);
   }
   {  /* KIT > TRIG: a track's held notes as the unit keeps them, LEGATO TRIG MODES, PORTAMENTO */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, T(0, AMP_DEC), 30);   /* a short note: its end is silent while the key is held */
      render(p, 0, 60, 0);
      const double one = head(0);
      CHECK(one > 1e-3 && tail(0) < 0.02 * one, "a short note: %g, then %g", one, tail(0));
      render(p, 0, 64, 0);
      CHECK(head(0) > 0.5 * one, "a key over a held one trigs: %g of %g", head(0), one);
      note_off(p, 0, 64);
      render(p, 0, -1, 0);
      CHECK(head(0) < 0.02 * one, "the key let go: the one under it sounds on with no trig: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 0);
      render(p, 0, 67, 0);
      CHECK(head(0) < 0.02 * one, "LEGATO AMP off: a key over a held one does not trig: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 1);
      render(p, 0, 69, 0);
      CHECK(head(0) > 0.5 * one, "LEGATO AMP on again: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 0);
      note_off(p, 0, 60); note_off(p, 0, 67); note_off(p, 0, 69);
      render(p, 0, 60, 0);
      CHECK(head(0) > 0.5 * one, "LEGATO AMP off: a key played alone trigs: %g of %g", head(0), one);
      set(p, OWN + LEGATO + 0, 1);
      set(p, OWN + LEGATO + TRACKS + 0, 0);   /* track 1's LEGATO FILT and LFO, track 2's LEGATO AMP: none is track 1's AMP */
      set(p, OWN + LEGATO + 2 * TRACKS + 0, 0);
      set(p, OWN + LEGATO + 1, 0);
      render(p, 0, 62, 0);
      CHECK(head(0) > 0.5 * one, "LEGATO FILT and LFO off, and track 2's AMP: track 1's key over a held one trigs: %g of %g", head(0), one);
      note_off(p, 0, 60); note_off(p, 0, 62);
      /* PORTAMENTO: a slow glide from a low note to a high one has few zero crossings at its start */
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      set(p, T(0, AMP_PORT), 100);
      render(p, 0, 36, 0);
      note_off(p, 0, 36);
      render(p, 0, 84, 0);
      const int always = crossings(0);
      note_off(p, 0, 84);
      set(p, OWN + PORTA + 0, 0);
      render(p, 0, 36, 0);
      note_off(p, 0, 36);
      render(p, 0, 84, 0);
      const int alone = crossings(0);
      CHECK(alone > 3 * always && alone > 100, "ONLY LEGATO: a note played alone does not glide: %d crossings, %d with ALWAYS", alone, always);
      render(p, 0, 36, 0);   /* over the 84 still held: PORT is back by now */
      const int over = crossings(0);
      note_off(p, 0, 84); note_off(p, 0, 36);
      render(p, 0, 36, 0);
      CHECK(over > 3 * crossings(0), "ONLY LEGATO: a note over a held one glides: %d crossings, %d played alone", over, crossings(0));
      done(p);
   }
   {  /* one pattern for all six */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + PAT_NUMBER, 5);
      set(p, OWN + PAT_BANK, 2);
      set(p, OWN + PAT_NOW, 1);
      for (int t = 0; t < TRACKS; ++t)
         CHECK(get(p, T(t, NUMBER)) == 5 && get(p, T(t, BANK)) == 2 && get(p, T(t, PAT_CHANGE)) == 1, "SUPER's pattern is track %d's: %g %g", t + 1, get(p, T(t, BANK)), get(p, T(t, NUMBER)));
      set(p, T(3, NUMBER), 2);
      CHECK(get(p, OWN + PAT_NUMBER) == 2, "a track's own pattern moved is SUPER's: %g", get(p, OWN + PAT_NUMBER));
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, NUMBER)) == 2, "and track %d's: %g", t + 1, get(p, T(t, NUMBER)));
      set(p, OWN + PAT_LINK, 0);
      set(p, T(3, NUMBER), 7);
      CHECK(get(p, T(3, NUMBER)) == 7 && get(p, T(0, NUMBER)) == 2 && get(p, OWN + PAT_NUMBER) == 2, "PER TRACK: each its own: %g %g", get(p, T(3, NUMBER)), get(p, T(0, NUMBER)));
      set(p, OWN + PAT_LINK, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, NUMBER)) == 2, "ALL TRACKS again: SUPER's, not track 4's, goes to track %d: %g", t + 1, get(p, T(t, NUMBER)));
      set(p, OWN + PAT_LINK, 0);
      set(p, OWN + PAT_NUMBER, 11);
      CHECK(get(p, T(3, NUMBER)) == 2 && get(p, OWN + PAT_NUMBER) == 11, "PER TRACK: SUPER's moves no track: %g", get(p, T(3, NUMBER)));
      set(p, OWN + PAT_LINK, 1);
      for (int t = 0; t < TRACKS; ++t) CHECK(get(p, T(t, NUMBER)) == 11, "ALL TRACKS again: SUPER's goes to track %d: %g", t + 1, get(p, T(t, NUMBER)));
      set(p, OWN + PAT_NUMBER, 0);
      set(p, OWN + PAT_BANK, 0);
      set(p, OWN + PAT_NOW, 0);
      set(p, OWN + PAT_LINK, 0);
      load_pattern(p, 12);
      render(p, 0, -1, 0);
      CHECK(length_of_track_2(p) == 16, "PER TRACK: track 2 keeps its pattern's length: %d", length_of_track_2(p));
      set(p, OWN + PAT_LINK, 1);
      render(p, 0, -1, 0);
      CHECK(length_of_track_2(p) == 12, "ALL TRACKS: the pattern's length is track 1's on track 2: %d", length_of_track_2(p));
      done(p);
   }
   {  /* TRANSPOSE */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      static float plain[FRAMES], other[FRAMES];
      for (int i = 0; i < 2; ++i) { const clap_plugin_t *x = i ? q : p; set(x, OWN + ROUTING, 2); set(x, OWN + AUTO, 0); set(x, T(0, AMP_DEC), 127); set(x, T(0, AMP_REL), 0); set(x, T(1, AMP_DEC), 127); }
      render(p, 0, 60, 0);
      memcpy(plain, out[0], sizeof plain);
      note_off(p, 0, 60);
      render(p, 1, 60, 0);
      memcpy(other, out[1], sizeof other);
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      render(q, 0, 48, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "track 1 at +12 plays C3 as C4");
      set(q, OWN + TR_TRACK + 0, 64 - 2);
      note_off(q, 0, 48);   /* the key goes as the note it began as, and only then the new transpose is taken */
      render(q, 0, -1, 0);
      CHECK(tail(0) < 1e-6, "a transpose changed under a held key leaves no note hanging: %g", tail(0));
      q->reset(q);
      set(q, OWN + TR, 64 + 5);
      set(q, OWN + TR_SCALE + 0, 1);
      set(q, OWN + TR_TRACK + 0, 64);
      render(q, 0, 60, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "FIX: the pattern's transpose leaves track 1 alone");
      note_off(q, 0, 60);
      render(q, 1, 55, 0);
      CHECK(!memcmp(other, out[1], sizeof other), "and moves track 2: G3 as C4");
      q->reset(q);
      set(q, OWN + TR, 64);
      set(q, OWN + TR_SCALE + 0, 2);
      set(q, OWN + TR_TRACK + 0, 64 + 1);
      render(q, 0, 60, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "MAJ in C: C4 at +1 is C#4, off the scale, and plays as C4");
      q->reset(q);
      set(q, OWN + TR_KEY + 0, 1);
      render(q, 0, 60, 0);
      CHECK(memcmp(plain, out[0], sizeof plain), "MAJ in C#: C#4 is on the scale and stays");
      q->reset(q);
      set(q, OWN + TR_SCALE + 0, 3);
      set(q, OWN + TR_KEY + 0, 9);
      set(q, OWN + TR_TRACK + 0, 64 + 1);
      render(q, 0, 60, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "MIN in A is C major's notes: C#4 plays as C4");
      q->reset(q);
      set(q, OWN + TR_SCALE + 0, 0);
      set(q, OWN + TR_TRACK + 0, 64 + 63);
      render(q, 0, 100, 0);
      CHECK(rms(0) < 1e-9, "a note transposed past G9 is not played: %g", rms(0));
      /* the settings are the pattern's */
      set(q, OWN + PAT_NUMBER, 3);
      CHECK(get(q, OWN + TR_TRACK + 0) == 64 && get(q, OWN + TR_KEY + 0) == 0, "another pattern has its own transposes: %g", get(q, OWN + TR_TRACK + 0));
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      set(q, OWN + PAT_NUMBER, 0);
      CHECK(get(q, OWN + TR_TRACK + 0) == 64 + 63 && get(q, OWN + TR_KEY + 0) == 9, "and the first one its own again: %g", get(q, OWN + TR_TRACK + 0));
      set(q, OWN + PAT_NUMBER, 3);
      q->reset(q);
      render(q, 0, 48, 0);
      CHECK(!memcmp(plain, out[0], sizeof plain), "pattern A04's +12 plays C3 as C4");
      done(p);
      done(q);
      /* a step's pitch alone is transposed too */
      p = create(44100);
      q = create(44100);
      for (int i = 0; i < 2; ++i) { const clap_plugin_t *x = i ? q : p; set(x, OWN + ROUTING, 2); set(x, T(0, AMP_DEC), 127); }
      load_notes(p, 16, 60, 67);
      load_notes(q, 16, 48, 55);
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      playing = 1;
      render(p, 0, -1, 0);
      memcpy(plain, out[0], sizeof plain);
      CHECK(crossings(0) > 0 && rms(0) > 1e-3, "the pattern sounds");
      render(q, 0, -1, 0);
      playing = 0;
      CHECK(!memcmp(plain, out[0], sizeof plain), "C3 then G3 alone at +12 sound as C4 then G4 alone");
      done(p);
      done(q);
      /* in POLY every voice takes the poly track's transpose */
      p = create(44100);
      q = create(44100);
      static float six[6][FRAMES];
      set(p, T(0, AMP_DEC), 127);   /* a note that hangs is heard */
      set(q, T(0, AMP_DEC), 127);
      set(p, OWN + POLY, 1);
      set(q, OWN + POLY, 1);
      set(q, OWN + TR_TRACK + 0, 64 + 12);
      render(p, 0, 60, 0);
      memcpy(six, out, sizeof six);
      CHECK(loud(), "POLY sounds");
      render(q, 0, 48, 0);
      CHECK(!memcmp(six, out, sizeof six), "POLY: the voice plays C3 as C4 at the poly track's +12");
      note_off(q, 0, 48);
      note_off(p, 0, 60);
      render(q, 0, -1, 0);
      render(p, 0, -1, 0);
      set(q, OWN + TR_TRACK + 0, 64);
      render(p, 0, 72, 0);   /* a note neither has played: the allocator picks alike */
      memcpy(six, out, sizeof six);
      render(q, 0, 72, 0);
      CHECK(!memcmp(six, out, sizeof six), "POLY: a transpose taken back is taken back on the next voice too");
      note_off(q, 0, 72);
      set(q, T(0, AMP_REL), 0);
      render(q, 0, -1, 0);
      render(q, 0, -1, 0);
      CHECK(!loud(), "and its note-off finds the voice: outputs %x", loud());
      done(p);
      done(q);
   }
   {  /* KIT ASSIGN's joystick: the bend, controllers 1 and 2 */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + MULTI_CH, 8);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 0); }
      render(p, 0, 60, 0);
      render(p, 0, -1, 0);
      const int plain = periods(0);
      const double level = rms(0);
      midi_now(p, 0xe0, 127, 127);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 1.10 * plain && periods(0) < 1.15 * plain, "the bend all the way right is a whole tone up: %d periods for %d", periods(0), plain);
      midi_now(p, 0xe0, 0, 0);
      render(p, 0, -1, 0);
      CHECK(periods(0) < 0.91 * plain && periods(0) > 0.87 * plain, "all the way left, MIRR on, a whole tone down: %d periods for %d", periods(0), plain);
      midi_now(p, 0xe0, 0, 64);
      render(p, 0, -1, 0);
      CHECK(abs(periods(0) - plain) <= 2, "and none at the centre: %d periods for %d", periods(0), plain);
      set(p, T(0, BEND), 3);
      CHECK(get(p, OWN + JOY + 1) == 3, "a track's BEND is JOY R's first DEST: %g", get(p, OWN + JOY + 1));
      midi_now(p, 0xe0, 127, 127);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 1.98 * plain && periods(0) < 2.04 * plain, "at 1OCT the bend is an octave: %d periods for %d", periods(0), plain);
      set(p, OWN + JOY + 1, 1);
      CHECK(get(p, T(0, BEND)) == 1, "and JOY R's first DEST is the track's BEND: %g", get(p, T(0, BEND)));
      midi_now(p, 0xe0, 0, 64);
      set(p, OWN + JOY + 18 + 2, 64);   /* JOY D's first row adds nothing: controller 1 is not the stick down */
      midi_now(p, 0xb0, 1, 127);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 0.8 * level, "controller 1 is the stick up: it closes the filter's width: %g of %g", rms(0), level);
      midi_now(p, 0xb0, 1, 0);
      midi_now(p, 0xb0, 2, 127);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 0.9 * level, "controller 2 is the stick down, whose row adds nothing now: %g of %g", rms(0), level);
      midi_now(p, 0xb0, 2, 0);
      midi_now(p, 0xb0, 1, 0);
      set(p, OWN + JOY + 12 + 0, 2);   /* JOY U's first row: AMP, VOL, down by 60 */
      set(p, OWN + JOY + 12 + 1, 5);
      set(p, OWN + JOY + 12 + 2, 64 - 60);
      midi_now(p, 0xb0, 1, 127);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 0.3 * level, "JOY U aimed at VOL turns it down: %g of %g", rms(0), level);
      midi_now(p, 0xb0, 1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 0.9 * level, "and back: %g of %g", rms(0), level);
      note_off(p, 0, 60);
      render(p, 2, 60, 0);
      render(p, 2, -1, 0);
      const int third = periods(2);
      midi_now(p, 0xe0, 127, 127);
      render(p, 2, -1, 0);
      CHECK(abs(periods(2) - third) <= 2, "a bend on track 1's channel leaves track 3 alone: %d periods for %d", periods(2), third);
      midi_now(p, 0xe7, 127, 127);
      render(p, 2, -1, 0);
      CHECK(periods(2) > 1.10 * third, "a bend on MULTI TRIG's channel bends every track: %d periods for %d", periods(2), third);
      done(p);
   }
   {  /* SWING: every second step later by the pattern's amount */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      load_pattern(p, 16);
      set(p, T(0, AMP_DEC), 20);
      playing = 1;
      render(p, 0, -1, 0);
      const double there = energy(0, 5700, 8600), after = energy(0, 8950, 11000);   /* step 2 starts at frame 5512, 0.6 of a step later at 8820 */
      set(p, OWN + SWING, 30);
      p->reset(p);
      render(p, 0, -1, 0);
      CHECK(energy(0, 5700, 8600) < 0.5 * there, "at 80%% step 2 is not there on time: %g of %g", energy(0, 5700, 8600), there);
      CHECK(energy(0, 8950, 11000) > 2 * after, "it comes 0.6 of a step later: %g for %g", energy(0, 8950, 11000), after);
      CHECK(fabs(energy(0, 11200, 13000) - there * 1800 / 2900) < 0.5 * there, "step 3 is on time: %g", energy(0, 11200, 13000));
      set(p, OWN + SWING, 0);
      p->reset(p);
      render(p, 0, -1, 0);
      CHECK(fabs(energy(0, 5700, 8600) - there) < 1e-9 * there, "and at 50%% all is as it was: %g for %g", energy(0, 5700, 8600), there);
      playing = 0;
      done(p);
   }
   {  /* slide: a lock on a step of the slide track moves to the value the parameter is next locked to */
      const clap_plugin_t *p = create(44100), *q = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      vol_locks = 1;
      for (int i = 0; i < 2; ++i) {
         const clap_plugin_t *x = i ? q : p;
         set(x, OWN + ROUTING, 2);
         set(x, T(0, AMP_DEC), 127);
         load_notes(x, 16, 60, 61);   /* one note, held */
      }
      vol_locks = 0;
      {  /* q: steps 1 and 2 of track 1 in pattern A01's slide track; VOL is locked on step 1, not on 2 */
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         CHECK(state->save(q, &os), "save");
         a.data[8 + 8 * OWNED + 2 + 20 + 8 * TRACKS] = 3;
         CHECK(state->load(q, &is), "load a slide track");
         free(a.data);
      }
      playing = 1;
      render(p, 0, -1, 0);
      const double low = energy(0, 6000, 16000), top = energy(0, 17500, 21500), second = energy(0, 6000, 9000);
      render(q, 0, -1, 0);
      playing = 0;
      CHECK(top > 20 * low * 4000 / 10000, "without a slide VOL jumps at step 4: %g then %g", low, top);
      CHECK(energy(0, 6000, 16000) > 5 * low, "with one it rises on the way there: %g for %g", energy(0, 6000, 16000), low);
      CHECK(energy(0, 12000, 16000) > 2 * energy(0, 6000, 10000), "and keeps rising: %g then %g", energy(0, 6000, 10000), energy(0, 12000, 16000));
      CHECK(energy(0, 6000, 9000) > 15 * second, "through step 2, which is in the slide track but does not lock VOL: %g for %g", energy(0, 6000, 9000), second);
      CHECK(fabs(energy(0, 17500, 21500) - top) < 0.2 * top, "to the same value at step 4: %g for %g", energy(0, 17500, 21500), top);
      done(p);
      done(q);
   }
   {  /* the arpeggiators */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, T(0, AMP_DEC), 127);
      set(p, T(0, AMP_REL), 0);
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      const int held = periods(0);   /* the newest key, G4, for half a second: 196 periods */
      CHECK(held > 185 && held < 205, "three keys held, no arpeggiator: the newest sounds: %d periods", held);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      set(p, OWN + ARP + 0, 1);   /* KEY */
      set(p, OWN + ARP + 2, 1);   /* UP */
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 135 && periods(0) < 175, "KEY, UP: C4, E4 and G4 in turn, a 16th each: %d periods", periods(0));
      set(p, OWN + ARP + 4, 1);   /* two octaves */
      render(p, 0, -1, 0);
      const int two = periods(0);
      CHECK(two > 180, "RNGE 2: the octave above in turn: %d periods", two);
      set(p, OWN + ARP + 4, 0);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "KEY: the keys gone, it stops: %g", rms(0));
      {  /* 0.10.1: in POLY the arpeggiator takes the keys as ever and plays into the voices (before, the key went past it and sounded as one held note) */
         set(p, OWN + POLY, 1);
         set(p, OWN + ARP + 4, 1);   /* two octaves: one key is two notes in turn, each on the next voice */
         render(p, 0, -1, 0);
         note_now(p, 0, 60, 1);
         render(p, 0, -1, 0);
         int voices = 0;
         for (int b = loud(); b; b >>= 1) voices += b & 1;
         CHECK(voices >= 2, "POLY, KEY, two octaves, one key held: its two notes play on voices in turn: outputs %x", loud());
         note_off(p, 0, 60);
         render(p, 0, -1, 0);
         render(p, 0, -1, 0);
         CHECK(loud() == 0, "POLY: the key gone, the arpeggiator stops: outputs %x", loud());
         set(p, OWN + ARP + 4, 0);
         set(p, OWN + POLY, 0);
         render(p, 0, -1, 0);
      }
      set(p, OWN + ARP + 0, 2);   /* SID */
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3 && periods(0) > 135 && periods(0) < 175, "SID: the keys gone, it plays on: %g, %d periods", rms(0), periods(0));
      note_now(p, 0, 72, 1);
      note_off(p, 0, 72);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "SID: one key stops it: %g", rms(0));
      set(p, OWN + ARP + 0, 1);
      set(p, OWN + ARP + 6, 0);   /* TRIG AMP off: only the first note trigs */
      set(p, T(0, AMP_DEC), 30);
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(head(0) > 1e-3 && tail(0) < 0.02 * head(0), "TRIG AMP off: the notes after the first do not trig: %g then %g", head(0), tail(0));
      const double untrigged = energy(0, 16537, 22050);   /* the fourth step */
      set(p, OWN + ARP + 6, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(energy(0, 16537, 22050) > 10 * untrigged, "TRIG AMP on: every note trigs: %g for %g", energy(0, 16537, 22050), untrigged);
      CHECK(bursts(0) >= 3 && bursts(0) <= 5, "a note every 16th: four in half a second at 120: %d", bursts(0));
      set(p, OWN + ARP + 6, 0);
      set(p, T(0, AMP_DEC), 127);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      render(p, 0, -1, 0);
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3 && periods(0) > 140 && periods(0) < 175, "TRIG AMP off: the one note's pitch goes through the chord: %d periods", periods(0));
      set(p, OWN + ARP + 6, 1);
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67);
      set(p, T(0, AMP_DEC), 127);
      /* the settings are the pattern's */
      set(p, OWN + PAT_NUMBER, 3);
      CHECK(get(p, OWN + ARP + 0) == 0 && get(p, OWN + ARP + 2) == 0, "another pattern has its own arpeggiator: MODE %g", get(p, OWN + ARP + 0));
      note_now(p, 0, 60, 1);
      note_off(p, 0, 60);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "there, with its arpeggiator off, a key is a key again and ends when let go: %g", rms(0));
      set(p, OWN + ARP + 0, 2);   /* SID in pattern A04 */
      set(p, OWN + PAT_NUMBER, 0);
      CHECK(get(p, OWN + ARP + 0) == 1 && get(p, OWN + ARP + 2) == 1, "and the first its own again: MODE %g", get(p, OWN + ARP + 0));
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3, "the cycle plays: %g", rms(0));
      set(p, OWN + PAT_NUMBER, 3);   /* another pattern: the cycle falls silent until a note takes that pattern's arpeggiator, as on the unit */
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "a pattern change silences the cycle: %g", rms(0));
      note_now(p, 0, 72, 1);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 1e-3, "and the next key starts the new pattern's: %g", rms(0));
      note_off(p, 0, 60); note_off(p, 0, 64); note_off(p, 0, 67); note_off(p, 0, 72);
      render(p, 0, -1, 0);
      {  /* 0.15.1: a step's chord is what the track's arpeggiator plays out of POLY too (before, only the step's own note):
            C3 with G3 and C4 over it has more periods in the half second than C3 alone */
         static uint8_t b[MX_PATTERN_SIZE];
         int count[2] = {0, 0};
         for (int chord = 1; chord >= 0; --chord) {
            pat_of(p, 6, b);
            for (int m = 0; m < 4; ++m) b[(m < 3 ? 0x30 * m : XP_NONE) + 7] = 1;   /* a note on step 1 */
            b[XP_PITCH] = 48;
            b[XP_CHORD + 7] = (uint8_t)chord;
            b[0x554] = (uint8_t)(2 * chord);
            b[0x17f8] = 55 << 1; b[0x17f9] = 0; b[0x17fa] = 60 << 1; b[0x17fb] = 0;
            pat_send(p, 6, b);
            command(p, MX_LOAD_PATTERN, 6);
            set(p, OWN + ARP + 0, 1);
            set(p, OWN + ARP + 1, 2);
            playing = 1;
            render(p, 0, -1, 0);
            playing = 0;
            count[chord] = periods(0);
            render(p, 0, -1, 0);
         }
         CHECK(count[0] > 40 && count[1] > count[0] * 5 / 4, "a chord on the step is heard in the arpeggio: %d periods with it, %d without", count[1], count[0]);
      }
      set(p, OWN + PAT_NUMBER, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-6, "all keys gone, silence: %g", rms(0));
      {  /* the rhythm and offset track from a state: every step an octave up */
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         CHECK(state->save(p, &os), "save");
         memset(a.data + 8 + 8 * OWNED + 2 + SCENE - 16 * TRACKS, 64 + 12, 16);
         CHECK(state->load(p, &is), "load a rhythm track");
         free(a.data);
      }
      note_now(p, 0, 60, 1); note_now(p, 0, 64, 1); note_now(p, 0, 67, 1);
      render(p, 0, -1, 0);
      CHECK(periods(0) > 270 && periods(0) < 400, "offsets of +12: the same an octave up: %d periods", periods(0));
      done(p);
   }
   {  /* the mutes */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + MULTI_CH, 8);
      for (int t = 0; t < TRACKS; ++t) { set(p, T(t, AMP_DEC), 127); set(p, T(t, AMP_REL), 0); }
      render(p, 0, 60, 0);
      CHECK(tail(0) > 1e-3, "a held key sounds: %g", tail(0));
      midi_now(p, 0xb0, 3, 127);
      CHECK(get(p, OWN + MUTE + 0) == 1, "controller 3 on a track's channel mutes it: %g", get(p, OWN + MUTE + 0));
      render(p, 0, -1, 0);
      CHECK(tail(0) < 1e-5, "muting a track releases its envelope: %g", tail(0));
      midi_now(p, 0xb0, 3, 0);
      CHECK(get(p, OWN + MUTE + 0) == 0, "and at 0 opens it: %g", get(p, OWN + MUTE + 0));
      set(p, OWN + MUTE + 0, 1);
      render(p, 0, 62, 0);
      CHECK(tail(0) > 1e-3, "a muted track still plays its own channel's notes: %g", tail(0));
      note_off(p, 0, 60); note_off(p, 0, 62);
      render(p, 0, -1, 0);
      set(p, OWN + MUTE + 2, 1);
      render(p, 7, 60, 0);
      CHECK(loud() == 0x3a, "MULTI TRIG plays the tracks that are not muted: outputs %x", loud());
      note_off(p, 7, 60);
      set(p, OWN + MUTE + 0, 0);
      set(p, OWN + MUTE + 2, 0);
      render(p, 7, 60, 0);
      CHECK(loud() == 0x3f, "and all six once they are open: outputs %x", loud());
      note_off(p, 7, 60);
      render(p, 0, -1, 0);
      load_pattern(p, 16);
      set(p, T(0, AMP_DEC), 40);
      playing = 1;
      render(p, 0, -1, 0);
      const double plays = rms(0);
      CHECK(plays > 1e-3 && loud() == 0x01, "track 1's pattern plays: %g, outputs %x", plays, loud());
      set(p, OWN + MUTE + 0, 1);
      render(p, 0, -1, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) < 1e-3 * plays, "a muted track's pattern plays nothing: %g of %g", rms(0), plays);
      set(p, OWN + MUTE + 0, 0);
      render(p, 0, -1, 0);
      CHECK(rms(0) > 0.5 * plays, "and plays again once open: %g of %g", rms(0), plays);
      playing = 0;
      done(p);
   }
   {  /* POLY: the track shown plays on all six, a voice a track */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + EDIT, 1);
      set(p, T(1, AMP_DEC), 127);
      set(p, OWN + POLY, 1);
      render(p, 1, 60, 0);
      note_now(p, 1, 64, 1);
      note_now(p, 1, 67, 1);
      render(p, 1, -1, 0);
      CHECK(loud() == 0x38, "three notes on track 2's channel are voices 6, 5 and 4: outputs %x", loud());
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0, "another track's channel plays nothing: outputs %x", loud());
      set(p, OWN + EDIT, 0);
      p->reset(p);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x20, "the poly track follows the track shown: outputs %x", loud());
      set(p, OWN + POLY, 0);
      render(p, 0, -1, 0);
      render(p, 0, 60, 0);
      CHECK(loud() == 0x01, "POLY off: track 1 alone again: outputs %x", loud());
      render(p, 3, 60, 0);
      CHECK(loud() & 0x08, "and track 4: outputs %x", loud());
      done(p);
   }
   {  /* The first POLY note uses voice 6. At power-on its machine must
          start with the note, exactly as track 6 does outside POLY. */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, OWN + EDIT, 5);
      set(p, O(5, MACHINE), 5);   /* FM+ STAT */
      set(p, T(5, AMP_DEC), 127);
      p->reset(p);
      render(p, 5, 60, 0);
      static float first[FRAMES];
      memcpy(first, out[5], sizeof first);
      CHECK(rms(5) > 1e-3, "the first note plays on track 6");
      set(p, OWN + POLY, 1);
      p->reset(p);
      render(p, 5, 60, 0);
      CHECK(!memcmp(first, out[5], sizeof first), "POLY and track 6 start FM+ STAT on the same note");
      done(p);
   }
   {  /* a machine change waits for the track's next note-on, as on the unit: until then the old machine goes on */
      const clap_plugin_t *p = create(44100);
      set(p, OWN + ROUTING, 2);
      render(p, 0, -1, 0);
      set(p, O(0, MACHINE), THRU);
      render(p, 0, -1, 1);
      CHECK(rms(0) < 1e-5, "THRU on track 1, no note yet: nothing passes and nothing sounds at the assign: %g", rms(0));
      render(p, 0, 60, 1);
      CHECK((loud() & 1) && tail(0) > 1e-3, "its first note starts it and it passes the input: outputs %x, %g", loud(), tail(0));
      render(p, 0, -1, 0);
      CHECK(tail(0) < 1e-5, "no input: silence: %g", tail(0));
      set(p, O(0, MACHINE), SAW);
      render(p, 0, -1, 1);
      CHECK(rms(0) < 1e-5, "SAW assigned: the routing word has no input any more, so nothing passes: %g", rms(0));
      render(p, 0, 60, 0);
      render(p, 0, -1, 0);
      CHECK((loud() & 1) && crossings(0) > 20, "and plays from its note: outputs %x, %d crossings", loud(), crossings(0));
      done(p);
   }
   {  /* the kit memory and SysEx */
      const clap_plugin_t *p = create(44100);
      uint8_t k[MX_KIT_SIZE], got[MX_KIT_SIZE];
      set(p, OWN + AUTO, 0);
      kit_of(p, 9, k);
      CHECK(k[0] == 0xff && k[0x0b] == 90 && k[0x1c1] == 1 && k[0x11 + 8 + 2] == 64 && k[0x2b8] == 60, "nothing in the memory yet: a new kit");
      memcpy(k, "TEST", 5);
      k[0x1c1] = 4; k[0x0b] = 55; k[0x11] = 77; k[0x11 + 32 + 1] = 100;                 /* track 1: SAW, level 55, UNIL 77, LFO1 DEST the raw 100 */
      k[0x1c1 + 1] = 0; k[0x0b + 1] = 80; k[0x11 + 72] = 99; k[0x11 + 72 + 8 + 2] = 101;   /* track 2: GND GND, the one machine not built */
      k[0x1c1 + 4] = 33; k[0x11 + 72 * 4 + 3] = 2 * 5; k[0x1c1 + 5] = 3; k[0x11 + 72 * 5 + 3] = 77;   /* track 5: DPRO DENS with the wave SAW; track 6: SID with WAVE MIX */
      k[0x1c1 + 2] = 13; k[0x1c7 + 2] = 2 | 0x08; k[0x1cf] = (uint8_t)(k[0x1cf] | 2 << 4);    /* track 3: REVERB on CD, reading BUS CD */
      k[0x2aa] &= (uint8_t)~8; k[0x2ad + 4] = 2; k[0x2ac] &= (uint8_t)~32; k[0x2b3 + 1] &= (uint8_t)~1;
      k[0x2b6] = 3; k[0x2b7] = 5; k[0x2b8] = 50; k[0x2b9] = 4;
      for (int t = 0; t < TRACKS; ++t) k[0x11 + 72 * t + 64] = 20;
      k[0x1d2 + 36 + 5] = 2; k[0x21a + 36 + 5] = 6; k[0x262 + 36 + 5] = (uint8_t)-30;   /* track 4's JOY U, second row */
      k[0x1d2 + 36 + 8] = 4; k[0x21a + 36 + 8] = 1; k[0x262 + 36 + 8] = 12;             /* and its VEL, first row */
      k[0x1d1] = 1 << 3;
      kit_send(p, 9, k);
      CHECK(get(p, T(0, 0)) != 77 && get(p, O(0, MACHINE)) == SAW - 0, "a kit received is in the memory, not played");
      kit_of(p, 9, got);
      CHECK(!memcmp(k, got, MX_KIT_SIZE), "and comes back byte for byte");
      info_rescans = 0;
      command(p, MX_LOAD_KIT, 9);
      CHECK(info_rescans, "a kit loaded: the host reads the parameters again");
      CHECK(get(p, O(0, MACHINE)) == SAW && get(p, T(0, LEVEL)) == 55 && get(p, T(0, 0)) == 77 && get(p, T(0, 33)) == 6, "track 1 of the kit: UNIL %g, LFO1 DEST %g", get(p, T(0, 0)), get(p, T(0, 33)));
      CHECK(get(p, O(1, MACHINE)) == 21 && get(p, T(1, LEVEL)) == 80 && get(p, T(1, 10)) == 101, "the unit's machine 0 loads as GND GND (0.10.0; before, as a GND SIN at level 0), the kit's level and pages with it: machine %g, level %g, DEC %g", get(p, O(1, MACHINE)), get(p, T(1, LEVEL)), get(p, T(1, 10)));
      CHECK(get(p, O(4, MACHINE)) == DENS && get(p, T(4, 3)) == 10 && get(p, O(5, MACHINE)) == SID && get(p, T(5, 3)) == 77, "the unit's machines 33 and 3 load as DENS and SID: %g %g", get(p, O(4, MACHINE)), get(p, O(5, MACHINE)));
      CHECK(get(p, O(2, MACHINE)) == 9 && get(p, O(2, INPUT)) == 5 && get(p, O(2, OUT_AB)) == 0 && get(p, O(2, OUT_CD)) == 1, "track 3: REVERB on CD from BUS CD: input %g", get(p, O(2, INPUT)));
      CHECK(get(p, T(3, 57)) == 0 && get(p, T(2, 57)) == 1 && get(p, OWN + TRIG_POS + 4) == 3 && get(p, OWN + PORTA + 5) == 0 && get(p, OWN + PORTA + 4) == 1
            && get(p, OWN + LEGATO + TRACKS) == 0 && get(p, OWN + LEGATO) == 1, "LP KEY, TRIG POS, KIT > TRIG of the kit");
      CHECK(get(p, OWN + MULTI_MODE) == 3 && get(p, OWN + SPLIT_KEY) == 50 && get(p, OWN + SPLIT_TRACK) == 4 && get(p, OWN + MENV_ATK) == 20, "MULTI TRIG of the kit (SEQ TRNSP): %g", get(p, OWN + MULTI_MODE));
      CHECK(get(p, OWN + JOY + JOY_PER * 3 + 15) == 2 && get(p, OWN + JOY + JOY_PER * 3 + 16) == 6 && get(p, OWN + JOY + JOY_PER * 3 + 17) == 64 - 30
            && get(p, T(3, 66)) == 4 && get(p, T(3, 67)) == 1 && get(p, T(3, 68)) == 64 + 12 && get(p, OWN + JOY + JOY_PER * 3 + 25) == 1 && get(p, OWN + JOY + JOY_PER * 2 + 25) == 0,
            "KIT ASSIGN of the kit: %g %g %g", get(p, OWN + JOY + JOY_PER * 3 + 15), get(p, OWN + JOY + JOY_PER * 3 + 16), get(p, OWN + JOY + JOY_PER * 3 + 17));
      p->reset(p);   /* a machine changed on a running track lets what the old one left in the filter through; not here */
      render(p, 0, 60, 0);
      CHECK(loud() == 3, "the kit plays: track 1 on AB, nothing on the bus track 3 reads: outputs %x", loud());
      p->reset(p);
      render(p, 1, 60, 0);
      CHECK(loud() == 0, "track 2 is empty: outputs %x", loud());
      command(p, MX_SAVE_KIT, 10);
      kit_of(p, 10, got);
      CHECK(!memcmp(k, got, MX_KIT_SIZE), "saved with nothing moved: the kit as it came, GND GND and the DigiPRO machine, SEQ TRNSP and TIMING with it");
      set(p, T(1, LEVEL), 100);   /* the GND GND track's level moved: it stays GND GND in the kit (0.10.0; before, a GND SIN took its place) */
      set(p, T(0, 33), 2);
      set(p, OWN + MENV_ATK, 21);
      set(p, O(2, INPUT), 1);
      command(p, MX_SAVE_KIT, 10);
      kit_of(p, 10, got);
      CHECK(got[0x1c1 + 1] == 0 && got[0x0b + 1] == 100 && got[0x11 + 72] == k[0x11 + 72] && got[0x11 + 32 + 1] == 32 && got[0x11 + 72 * 5 + 64] == 21 && got[0x1c7 + 2] == (2 | 0x50) && !(got[0x1cf] >> 4 & 3),
            "what moved is written: machine %d, level %d, LFO1 DEST %d, input %x", got[0x1c1 + 1], got[0x0b + 1], got[0x11 + 32 + 1], got[0x1c7 + 2]);
      got[0x1c1 + 1] = k[0x1c1 + 1]; got[0x0b + 1] = k[0x0b + 1]; got[0x11 + 72] = k[0x11 + 72]; got[0x11 + 32 + 1] = k[0x11 + 32 + 1]; got[0x1c7 + 2] = k[0x1c7 + 2]; got[0x1cf] = k[0x1cf];
      for (int t = 0; t < TRACKS; ++t) got[0x11 + 72 * t + 64] = 20;
      CHECK(!memcmp(k, got, MX_KIT_SIZE), "and nothing else");
      /* refused: a wrong checksum, a wrong length, another version, a cut message, an empty place to load */
      static uint8_t msg[MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
      memset(k + 0x0b, 1, 6);
      const int n = mx_dump(MX_KIT, MX_KIT_VERSION, 9, k, MX_KIT_SIZE, msg, runs);
      for (int bad = 0; bad < 4; ++bad) {
         static uint8_t m[sizeof msg];
         memcpy(m, msg, sizeof m);
         if (bad == 0) m[n - 4] ^= 1;
         if (bad == 1) m[n - 2] ^= 1;
         if (bad == 2) m[7] = 3;
         if (bad == 3) m[n - 9] = 0xf7;
         sysex(p, m, bad == 3 ? n - 8 : n);
         kit_of(p, 9, got);
         CHECK(got[0x0b] == 55, "a bad dump %d taken", bad);
      }
      command(p, MX_LOAD_KIT, 77);
      CHECK(get(p, T(0, LEVEL)) == 55, "an empty place loaded");
      sysex(p, msg, n);
      command(p, MX_LOAD_KIT, 9);
      p->reset(p);   /* else the level gets there by the knobs' slew */
      render(p, 0, 60, 0);
      CHECK(get(p, T(0, LEVEL)) == 1 && rms(0) < 1e-4, "the same kit at level 1: track 1's level %g, output %g", get(p, T(0, LEVEL)), rms(0));
      done(p);
   }
   {  /* a pattern's SysEx dump */
      const clap_plugin_t *p = create(44100);
      static uint8_t b[MX_PATTERN_SIZE], got[MX_PATTERN_SIZE], kit[MX_KIT_SIZE], msg[MX_MESSAGE(MX_PATTERN_SIZE)];
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      pat_of(p, 5, b);
      CHECK(b[XP_LENGTH] == 16 && b[XP_PITCH] == 0xff && b[XP_LOCKS] == 0xff && b[XP_SWING + 7] == 0xaa && b[XP_ARP_SPEED] == 5 && b[XP_MIDI_SWING + 7] == 0xaa && !b[XP_AMP + 7],
            "a pattern never touched is a cleared one");
      for (int m = 0; m < 4; ++m) b[(m < 3 ? 0x30 * m : XP_NONE) + 6] = b[(m < 3 ? 0x30 * m : XP_NONE) + 7] = 0x55;   /* track 1: a note on every second step */
      for (int i = 0; i < 16; i += 2) b[XP_PITCH + i] = 60;
      b[XP_SLOTS + 1] = 1 << 5;        /* its VOL locked, slot 0: 0 on step 3, the render's second note */
      b[XP_LOCKS + 2] = 0;
      b[XP_LOCKS - 1] = 1;             /* one slot taken, as the unit counts them at +0x556 */
      b[XP_KIT] = 9;
      b[XP_TR_TRACK] = 12;
      b[XP_AMOUNT + 3] = 20;
      b[XP_ARP_STEPS + 3] = 70;
      b[0xc0 + 3] = 0x77;              /* something on a MIDI track */
      pat_send(p, 5, b);
      pat_of(p, 5, got);
      CHECK(!memcmp(b, got, MX_PATTERN_SIZE), "a pattern received comes back byte for byte");
      command(p, MX_LOAD_PATTERN, 5);
      CHECK(get(p, OWN + PAT_BANK) == 0 && get(p, OWN + PAT_NUMBER) == 5 && get(p, T(3, NUMBER)) == 5, "LOAD PATTERN: number %g", get(p, OWN + PAT_NUMBER));
      set(p, OWN + SPLIT_KEY, 60);   /* a flush: the parameters show the pattern's settings */
      CHECK(get(p, OWN + TR_TRACK) == 64 + 12 && get(p, OWN + SWING) == 20, "its TRANSPOSE and swing: %g %g", get(p, OWN + TR_TRACK), get(p, OWN + SWING));
      set(p, T(0, AMP_DEC), 20);
      playing = 1;
      render(p, 0, -1, 0);
      CHECK(loud() == 1 && energy(0, 0, 8000) > 100 * energy(0, 12000, 20000), "it plays on track 1, the first note and not the locked second: outputs %x, %g then %g", loud(), energy(0, 0, 8000), energy(0, 12000, 20000));
      const double whole = rms(0);
      b[XP_LOCKS] = 0;   /* VOL 0 on the first note too */
      b[XP_TR_TRACK] = 5;
      pat_send(p, 5, b);
      set(p, OWN + SPLIT_KEY, 60);
      CHECK(get(p, OWN + TR_TRACK) == 64 + 5, "a dump of the pattern playing: the parameters show its settings: %g", get(p, OWN + TR_TRACK));
      p->reset(p);
      render(p, 0, -1, 0);
      CHECK(rms(0) < whole / 20, "with every note's VOL locked at 0 it is silent: %g of %g", rms(0), whole);
      playing = 0;
      /* its kit: nothing there yet, so the kit stayed; once kit 10 is in the memory, the pattern beginning brings it */
      CHECK(get(p, T(0, LEVEL)) == 127, "no kit 10 yet: the kit stays");
      kit_of(p, 9, kit);
      kit[0x1c1] = 4; kit[0x0b] = 44;
      kit_send(p, 9, kit);
      command(p, MX_LOAD_PATTERN, 0);
      command(p, MX_LOAD_PATTERN, 0);
      CHECK(get(p, T(0, LEVEL)) == 127, "pattern A01 names no kit");
      command(p, MX_LOAD_PATTERN, 5);
      command(p, MX_LOAD_PATTERN, 5);
      CHECK(get(p, T(0, LEVEL)) == 44, "the pattern brings its kit: track 1's level %g", get(p, T(0, LEVEL)));
      set(p, T(0, LEVEL), 99);
      command(p, MX_LOAD_PATTERN, 0);
      command(p, MX_LOAD_PATTERN, 0);
      CHECK(get(p, T(0, LEVEL)) == 99, "a pattern with no kit leaves the kit as it is played");
      kit[0x0b] = 61;
      kit_send(p, 12, kit);
      b[XP_KIT] = 12;
      pat_send(p, 0, b);   /* a dump of the pattern playing brings its kit at once, as on the unit */
      command(p, MX_KIT_ASK, 0);
      CHECK(get(p, T(0, LEVEL)) == 61, "a dump of the pattern playing brings its kit: %g", get(p, T(0, LEVEL)));
      b[XP_KIT] = 9;
      /* refused: a dump of another version, a wrong checksum */
      b[XP_LENGTH] = 32;
      for (int v = 1; v <= 7; v += 6) {   /* the unit takes versions 2 to 6 */
         sysex(p, msg, pat_make(5, v, b, msg));
         pat_of(p, 5, got);
         CHECK(got[XP_LENGTH] == 16, "a pattern of version %d taken", v);
      }
      int n = pat_make(5, MX_PATTERN_VERSION, b, msg);
      msg[n - 4] ^= 1;
      sysex(p, msg, n);
      pat_of(p, 5, got);
      CHECK(got[XP_LENGTH] == 16, "a pattern with a wrong checksum taken");
      done(p);
   }
   {  /* Mono Extra 0.3.0: the dumps Mono Super's receiver did not take, and a file of dumps */
      enum { SONG = 0x12d0, SLOT = 0x108, SONGS = 0x7e39b8, SLOTS = 0x7162a0, PATTERNS = 0x716ae4, LIST = XP_CHORD_LIST };
      const clap_plugin_t *p = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
      CHECK(p && p->init(p) && p->activate(p, 44100, 1, 4096), "create Mono Extra");
      const mx_panel_ext_t *px = p->get_extension(p, MX_PANEL_EXT);
      static uint8_t b[MX_PATTERN_SIZE], msg[MX_MESSAGE(MX_PATTERN_SIZE)], runs[2 * MX_PATTERN_SIZE], kit[MX_KIT_SIZE], file[6 * MX_MESSAGE(MX_PATTERN_SIZE)];
      static int16_t m[MX_PATTERN_SIZE];
      uint8_t song[SONG], slot[SLOT];
      CHECK(px && px->sysex && px->memory, "the panel's extension");
      /* a song's dump goes into the song memory at its number; only version 2, only 24 places */
      memset(song, 0, SONG);
      memcpy(song, "A SONG", 7);
      for (int r = 0; r < 200; ++r) {   /* rows such as the unit's EDIT SONG makes: a pattern, how often, a range of steps, transposes, a tempo */
         uint8_t *w = song + 16 + 24 * r;
         w[0] = (uint8_t)(r < 150 ? r % 128 : r == 150 ? 0xfe : 0xff); w[2] = (uint8_t)(r % 64); w[3] = (uint8_t)(r % 150); w[4] = (uint8_t)(r % 64); w[5] = (uint8_t)(r * 7 % 64);
         w[6] = (uint8_t)(r % 63); w[7] = (uint8_t)(w[6] + 2 + r % (63 - w[6]));
         for (int i = 0; i < 13; ++i) w[8 + i] = (uint8_t)((r + 5 * i) % 97 - 48);
         w[0x15] = (uint8_t)r;
         w[0x16] = (uint8_t)(r % 3 ? 0xff : 0); w[0x17] = (uint8_t)(r % 3 ? 0xff : 30 + r);
      }
      px->memory(p, SONGS + 7 * SONG, 1, m);
      CHECK(m[0] == 0xff, "no song at place 8 yet: %d", m[0]);
      sysex(p, msg, mx_dump(MX_SONG, 2, 7, song, SONG, msg, runs));
      px->memory(p, SONGS + 7 * SONG, SONG, m);
      { int bad = 0; for (int i = 0; i < SONG; ++i) bad += m[i] != song[i]; CHECK(!bad, "a song's dump in the memory: %d bytes differ", bad); }
      sysex(p, msg, mx_dump(MX_SONG, 3, 8, song, SONG, msg, runs));
      sysex(p, msg, mx_dump(MX_SONG, 2, 24, song, SONG, msg, runs));
      px->memory(p, SONGS + 8 * SONG, 1, m);
      CHECK(m[0] == 0xff, "a song of version 3 taken");
      sysex(p, msg, mx_dump(MX_SONG, 2, 9, song, 100, msg, runs));   /* a short one reaches as far as it goes */
      px->memory(p, SONGS + 9 * SONG, 102, m);
      CHECK(m[0] == 'A' && m[99] == song[99] && m[100] == 0 && m[101] == 0, "a short song: %d %d %d", m[99], m[100], m[101]);
      /* a GLOBAL slot's: version 3 as it is, version 2 with the four settings it did not have; the slot in use at once */
      px->memory(p, SLOTS + 1 * SLOT, SLOT, m);
      for (int i = 0; i < SLOT; ++i) slot[i] = (uint8_t)m[i];
      slot[1] = 4;                                       /* BASE CHANNEL 5 */
      slot[0xfe] = 1; slot[0xff] = 2; slot[0x100] = 100; slot[0x101] = 1;   /* JOYSTICK FULL, VELOCITY FIXED at 100, KNOB RESOLUTION 32 */
      sysex(p, msg, mx_dump(MX_GLOBAL, 3, 1, slot, SLOT, msg, runs));
      px->memory(p, SLOTS + 1 * SLOT, SLOT, m);
      { int bad = 0; for (int i = 0; i < SLOT; ++i) bad += m[i] != slot[i]; CHECK(!bad, "a slot's dump in the memory: %d bytes differ", bad); }
      sysex(p, msg, mx_dump(MX_GLOBAL, 2, 2, slot, SLOT, msg, runs));
      px->memory(p, SLOTS + 2 * SLOT, SLOT, m);
      CHECK(m[1] == 4 && m[0xfe] == 0 && m[0xff] == 0 && m[0x100] == 0x7f && m[0x101] == 0, "a slot of version 2: %d %d %d %d", m[0xfe], m[0xff], m[0x100], m[0x101]);
      sysex(p, msg, mx_dump(MX_GLOBAL, 4, 3, slot, SLOT, msg, runs));
      sysex(p, msg, mx_dump(MX_GLOBAL, 3, 8, slot, SLOT, msg, runs));
      px->memory(p, SLOTS + 3 * SLOT, 2, m);
      CHECK(m[1] == 0, "a slot of version 4 taken");
      CHECK(get(p, OWN + ROUTING) != 2, "ROUTING before: %g", get(p, OWN + ROUTING));
      slot[0xfc] = 2;                                    /* 6xMONO */
      sysex(p, msg, mx_dump(MX_GLOBAL, 3, 0, slot, SLOT, msg, runs));
      CHECK(get(p, OWN + ROUTING) == 2, "the slot in use is taken up at once: ROUTING %g", get(p, OWN + ROUTING));
      /* a dump may hold anything: what no window of the unit's can set is brought to the nearest it can */
      {
         uint8_t wild[SONG];
         memcpy(wild, song, SONG);
         wild[16] = 0x90; wild[16 + 3] = 250; wild[16 + 6] = 70; wild[16 + 7] = 3; wild[16 + 8] = 100; wild[16 + 0x16] = 0; wild[16 + 0x17] = 5;
         sysex(p, msg, mx_dump(MX_SONG, 2, 12, wild, SONG, msg, runs));
         px->memory(p, SONGS + 12 * SONG + 16, 24, m);
         CHECK(m[0] == 0xff && m[3] == 199 && m[6] == 62 && m[7] == 64 && m[8] == 48 && m[0x16] == 0 && m[0x17] == 30, "a song's row out of range: %d %d %d %d %d %d", m[0], m[3], m[6], m[7], m[8], m[0x17]);
         px->memory(p, SONGS + 12 * SONG + 16 + 24, SONG - 16 - 24, m);
         { int bad = 0; for (int i = 0; i < SONG - 40; ++i) bad += m[i] != song[40 + i]; CHECK(!bad, "its other rows: %d bytes differ", bad); }
         memset(wild, 0xa5, SLOT);
         sysex(p, msg, mx_dump(MX_GLOBAL, 3, 7, wild, SLOT, msg, runs));
         px->memory(p, SLOTS + 7 * SLOT, SLOT, m);
         CHECK(m[1] == 15 && m[2] == 6 && m[0x12] == 15 && m[0x18] == 127 && m[0x3c] == 0x77 && m[0x5c] == 127 && m[0x7c] == 62 && m[0x9c] == 2 && m[0xbc] == 0xd0 && m[0xdc] == 7 && m[0xfc] == 2 && m[0x100] == 127,
               "a slot out of range: %d %d %d %d %d %d %d %d %d %d", m[1], m[2], m[0x12], m[0x18], m[0x3c], m[0x5c], m[0x7c], m[0x9c], m[0xbc], m[0xdc]);
      }
      /* a pattern of version 5: a KEY of the third SCALE counted the other way, the MIDI tracks' too */
      mx_pattern_clear(b);
      b[XP_TR_SCALE + 1] = 2; b[XP_TR_KEY + 1] = 3;
      b[XP_TR_SCALE + 2] = 1; b[XP_TR_KEY + 2] = 3;
      b[0x440 + 4] = 2; b[0x446 + 4] = 5;
      b[XU_MASK + 8 * 3 + 7] = 0x21;                     /* MIDI track 4: steps 1 and 6 */
      b[XP_ARP_PLAY + 2] = 2 | 12 << 3; b[XP_MIDI_ARP + 2] = 2 | 13 << 3;   /* OJMP 12 and 13: four bits (0.20.3) */
      sysex(p, msg, pat_make(20, 5, b, msg));
      px->memory(p, PATTERNS + 20 * MX_PATTERN_SIZE, MX_PATTERN_SIZE, m);
      CHECK(m[XP_TR_KEY + 1] == 9 && m[XP_TR_KEY + 2] == 3 && m[0x446 + 4] == 7, "version 5's keys: %d %d %d", m[XP_TR_KEY + 1], m[XP_TR_KEY + 2], m[0x446 + 4]);
      CHECK(m[XU_MASK + 8 * 3 + 7] == 0x21, "the MIDI tracks' steps come with a pattern: %#x", m[XU_MASK + 8 * 3 + 7]);
      CHECK(m[XP_ARP_PLAY + 2] == (2 | 12 << 3) && m[XP_MIDI_ARP + 2] == (2 | 13 << 3), "an OJMP above 7 comes whole, a track's and a MIDI track's: %#x %#x", m[XP_ARP_PLAY + 2], m[XP_MIDI_ARP + 2]);
      /* versions 2 to 4: a step's chord notes stood the other way round, the step's own note last. Version 3 also
         loses the chord of a step with no trig. Version 2 had its counts a byte further on. */
      for (int v = 2; v <= 4; ++v) {
         mx_pattern_clear(b);
         b[XP_AMP + 7] = 0x10;                           /* track 1 step 5: a trig, the note 60, a chord of 64 and 67 */
         b[XP_CHORD + 7] = 0x10;
         b[XP_PITCH + 4] = 60;
         b[LIST] = 64 << 1; b[LIST + 1] = 4;
         b[LIST + 2] = 67 << 1; b[LIST + 3] = 4;
         b[XP_CHORD + 8 + 6] = 0x02;                     /* track 2 step 10: no trig, the note 50, a chord of 70 */
         b[XP_PITCH + 64 + 9] = 50;
         b[LIST + 4] = 70 << 1; b[LIST + 5] = 0x40 | 9;
         b[XP_CHORDS + (v == 2)] = 3;
         sysex(p, msg, pat_make(21 + v, v, b, msg));
         px->memory(p, PATTERNS + (21 + v) * MX_PATTERN_SIZE, MX_PATTERN_SIZE, m);
         CHECK(m[XP_PITCH + 4] == 67 && m[LIST] == 64 << 1 && m[LIST + 1] == 4 && m[LIST + 2] == 60 << 1 && m[LIST + 3] == 4,
               "version %d: step 5's notes %d, %d %d", v, m[XP_PITCH + 4], m[LIST] >> 1, m[LIST + 2] >> 1);
         CHECK((m[XP_ARP_PLAY] & 8) && !(m[XP_ARP_PLAY + 2] & 8), "version %d: the arpeggiator's bit: %d %d", v, m[XP_ARP_PLAY], m[XP_ARP_PLAY + 2]);
         if (v == 3) CHECK(m[XP_CHORDS] == 2 && !m[XP_CHORD + 8 + 6] && m[XP_PITCH + 64 + 9] == 50, "version 3: a chord with no trig goes: %d notes, %#x, %d", m[XP_CHORDS], m[XP_CHORD + 8 + 6], m[XP_PITCH + 64 + 9]);
         else CHECK(m[XP_CHORDS] == 3 && m[XP_PITCH + 64 + 9] == 70 && m[LIST + 4] == 50 << 1 && m[LIST + 5] == (0x40 | 9), "version %d: step 10's notes %d, %d (%d in all)", v, m[XP_PITCH + 64 + 9], m[LIST + 4] >> 1, m[XP_CHORDS]);
      }
      /* a file: each dump to its place, the others counted; the playing pattern's kit is loaded */
      CHECK(get(p, T(0, LEVEL)) == 127, "track 1's level before (the plug-in's own start, 0.6.0): %g", get(p, T(0, LEVEL)));
      kit_of(p, 0, kit);
      int n = 0, taken[7];
      memcpy(file + n, "junk\xf0\x7e\x00\xf7", 8); n += 8;                                       /* not the unit's: not counted */
      kit[0x0b] = 55; n += mx_dump(MX_KIT, MX_KIT_VERSION, 0, kit, MX_KIT_SIZE, file + n, runs);
      kit[0x0b] = 33; n += mx_dump(MX_KIT, MX_KIT_VERSION, 3, kit, MX_KIT_SIZE, file + n, runs);
      n += mx_dump(MX_KIT, MX_KIT_VERSION, 4, kit, MX_KIT_SIZE, file + n, runs); file[n - 4] ^= 1;   /* a wrong checksum */
      mx_pattern_clear(b); b[XP_KIT] = 3; b[XP_LENGTH] = 48;
      n += pat_make(0, MX_PATTERN_VERSION, b, file + n);
      n += mx_dump(MX_SONG, 2, 11, song, SONG, file + n, runs);
      slot[1] = 6; n += mx_dump(MX_GLOBAL, 3, 5, slot, SLOT, file + n, runs);
      memcpy(file + n, "\xf0\x00\x20\x3c\x03\x00\x5d\x01\x02\xf7", 10); n += 10;                  /* a DigiPRO waveform's, cut short: refused since 0.12.0 (before, passed over) */
      px->sysex(p, file, (size_t)n, taken);
      if (callbacks) { callbacks = 0; p->on_main_thread(p); }
      CHECK(taken[0] == 2 && taken[1] == 1 && taken[2] == 1 && taken[3] == 1 && taken[4] == 2 && taken[5] == 0, "a file's dumps: %d %d %d %d, refused %d, other %d", taken[0], taken[1], taken[2], taken[3], taken[4], taken[5]);
      CHECK(get(p, T(0, LEVEL)) == 33, "the playing pattern's kit is loaded: track 1's level %g", get(p, T(0, LEVEL)));
      px->memory(p, PATTERNS, MX_PATTERN_SIZE, m);
      CHECK(m[XP_LENGTH] == 48 && m[XP_KIT] == 3, "the pattern from the file: length %d, kit %d", m[XP_LENGTH], m[XP_KIT]);
      px->memory(p, SONGS + 11 * SONG, 2, m);
      CHECK(m[0] == 'A', "the song from the file");
      px->memory(p, SLOTS + 5 * SLOT, 2, m);
      CHECK(m[1] == 6, "the slot from the file");
      px->memory(p, 0x70059c + 4 * MX_KIT_SIZE, 1, m);
      CHECK(m[0] == -1, "the damaged kit is not in the memory");
      /* the kit being played comes again: it is loaded; a file's only kit is loaded */
      kit[0x0b] = 21; n = mx_dump(MX_KIT, MX_KIT_VERSION, 3, kit, MX_KIT_SIZE, file, runs);
      kit[0x0b] = 22; n += mx_dump(MX_KIT, MX_KIT_VERSION, 9, kit, MX_KIT_SIZE, file + n, runs);
      px->sysex(p, file, (size_t)n, taken);
      if (callbacks) { callbacks = 0; p->on_main_thread(p); }
      CHECK(taken[0] == 2 && get(p, T(0, LEVEL)) == 21, "the kit being played came again: level %g", get(p, T(0, LEVEL)));
      kit[0x0b] = 77; n = mx_dump(MX_KIT, MX_KIT_VERSION, 40, kit, MX_KIT_SIZE, file, runs);
      px->sysex(p, file, (size_t)n, taken);
      if (callbacks) { callbacks = 0; p->on_main_thread(p); }
      CHECK(taken[0] == 1 && get(p, T(0, LEVEL)) == 77, "a file's only kit is loaded: level %g", get(p, T(0, LEVEL)));
      px->sysex(p, file, 20, taken);   /* a file cut short */
      CHECK(!taken[0] && !taken[4] && !taken[5] && get(p, T(0, LEVEL)) == 77, "a file cut short: %d %d %d", taken[0], taken[4], taken[5]);
      {  /* 0.11.0: Export All is every place of the four memories, and an instance that imports it then exports the same bytes */
         int c[5], d[5];
         size_t size = 0, size2 = 0;
         uint8_t *all = px->sysex_out(p, XE_ALL, &size, c);
         CHECK(all && c[0] == 128 && c[1] == 128 && c[2] == 24 && c[3] == 8 && size > 100000, "Export All: %d kits, %d patterns, %d songs, %d slots, %zu bytes", c[0], c[1], c[2], c[3], size);
         const clap_plugin_t *q = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
         q->init(q);
         q->activate(q, 44100, 1, 512);
         const mx_panel_ext_t *qx = q->get_extension(q, MX_PANEL_EXT);
         qx->sysex(q, all, size, taken);
         if (callbacks) { callbacks = 0; q->on_main_thread(q); }
         CHECK(taken[0] == 128 && taken[1] == 128 && taken[2] == 24 && taken[3] == 8 && !taken[4], "all of it imported: %d %d %d %d, %d refused", taken[0], taken[1], taken[2], taken[3], taken[4]);
         uint8_t *again = qx->sysex_out(q, XE_ALL, &size2, d);
         CHECK(again && size2 == size && !memcmp(all, again, size), "exported again from the other instance: the same %zu bytes (%zu)", size, size2);
         free(again);
         free(all);
         uint8_t *one = px->sysex_out(p, XE_PAT_KIT, &size, c);
         CHECK(one && c[0] == 1 && c[1] == 1 && !c[2] && !c[3] && one[6] == MX_KIT, "the pattern playing and its kit, the kit first: %d %d %d %d", c[0], c[1], c[2], c[3]);
         free(one);
         done(q);
      }
      {  /* 0.16.0: SYSEX RECEIVE's SPEC and VERF and SYSEX SEND's RANGE: dumps go to places from the ones named, or are only
            judged; kits from one place to another go out */
         const clap_plugin_t *p = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
         CHECK(p && p->init(p) && p->activate(p, 44100, 1, 4096), "create Mono Extra for the places");
         const mx_panel_ext_t *px = p->get_extension(p, MX_PANEL_EXT);
         static uint8_t kit[MX_KIT_SIZE], back[MX_KIT_SIZE], pat[MX_PATTERN_SIZE], file[4 * MX_MESSAGE(MX_PATTERN_SIZE)], runs[2 * MX_PATTERN_SIZE];
         int n = 0, taken[7], c[5];
         size_t size = 0;
         kit_of(p, 0, kit);
         memcpy(kit, "FIRST\0\0\0\0\0", 11); n += mx_dump(MX_KIT, MX_KIT_VERSION, 3, kit, MX_KIT_SIZE, file + n, runs);
         memcpy(kit, "SECOND\0\0\0\0", 11); n += mx_dump(MX_KIT, MX_KIT_VERSION, 90, kit, MX_KIT_SIZE, file + n, runs);
         pat_of(p, 0, pat);
         pat[XP_LENGTH] = 24;
         n += pat_make(7, MX_PATTERN_VERSION, pat, file + n);
         px->sysex_to(p, file, (size_t)n, NULL, true, taken);
         kit_of(p, 3, back);
         CHECK(taken[0] == 2 && taken[1] == 1 && !taken[4] && memcmp(back, "FIRST", 5), "verify only: %d kits and %d pattern good, nothing stored", taken[0], taken[1]);
         const int from[4] = {10, 20, -1, -1};
         px->sysex_to(p, file, (size_t)n, from, false, taken);
         if (callbacks) { callbacks = 0; p->on_main_thread(p); }
         kit_of(p, 10, back);
         CHECK(taken[0] == 2 && taken[1] == 1 && !memcmp(back, "FIRST", 5), "kits from place 11: the first there: %.6s", (const char *)back);
         kit_of(p, 11, back);
         CHECK(!memcmp(back, "SECOND", 6), "the second at the next place: %.6s", (const char *)back);
         kit_of(p, 3, back);
         CHECK(memcmp(back, "FIRST", 5), "and not at its own");
         pat_of(p, 20, pat);
         CHECK(pat[XP_LENGTH] == 24, "the pattern at place 21: length %d", pat[XP_LENGTH]);
         pat_of(p, 7, pat);
         CHECK(pat[XP_LENGTH] == 16, "and not at its own: length %d", pat[XP_LENGTH]);
         const int last[4] = {127, -1, -1, -1};
         px->sysex_to(p, file, (size_t)n, last, false, taken);
         if (callbacks) { callbacks = 0; p->on_main_thread(p); }
         CHECK(taken[0] == 1 && taken[4] == 1 && taken[1] == 1, "from the last place: one kit taken, one past the end refused: %d %d", taken[0], taken[4]);
         uint8_t *out = px->sysex_range(p, XE_KIT, 10, 11, &size, c);
         CHECK(out && c[0] == 2 && !c[1] && size > 200 && out[6] == MX_KIT && out[9] == 10, "kits 11 to 12 go out: %d, %zu bytes, the first's place %d", c[0], size, out ? out[9] : -1);
         free(out);
         out = px->sysex_range(p, XE_PAT_KIT, 20, 20, &size, c);
         CHECK(out && c[1] == 1 && c[0] == 1, "pattern 21 goes out with its kit: %d patterns, %d kits", c[1], c[0]);
         free(out);
         done(p);
      }
      {  /* 0.14.0: a MIDI track's step holds more than six notes. A pattern's dump with twenty on one step, nine on another
            track's and one more elsewhere is taken, goes out again as it came, and the state keeps all of them */
         const clap_plugin_t *p = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
         CHECK(p && p->init(p) && p->activate(p, 44100, 1, 4096), "create Mono Extra for the MIDI notes");
         const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
         static uint8_t pat[MX_PATTERN_SIZE], back[MX_PATTERN_SIZE];
         int n = 0;
         pat_of(p, 4, pat);
         pat[0xc0 + 7] = 0x09;        /* MIDI track 1: NOTE trigs on steps 1 and 4 */
         pat[0xc0 + 8 * 2 + 7] = 0x08;   /* MIDI track 3: one on step 4 */
         #define NOTE(step, track, note) (pat[0x14d8 + 2 * n] = (uint8_t)(((step) | (track) << 6 | (note) << 9) >> 8), pat[0x14d8 + 2 * n + 1] = (uint8_t)((step) | (track) << 6), ++n)
         for (int i = 0; i < 20; ++i) NOTE(0, 0, 100 - 3 * i);   /* in no order of pitch: the order they were put in is kept */
         NOTE(3, 0, 60);
         for (int i = 0; i < 9; ++i) NOTE(3, 2, 40 + 5 * i);
         #undef NOTE
         pat[0x552] = 0; pat[0x553] = (uint8_t)n;
         pat_send(p, 4, pat);
         pat_of(p, 4, back);
         CHECK(!memcmp(pat + 0x14d8, back + 0x14d8, 800) && back[0x553] == 30 && !memcmp(pat + 0xc0, back + 0xc0, 48), "thirty notes on three steps of the MIDI tracks come back as sent: %d", back[0x553]);
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         const clap_plugin_t *q = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
         q->init(q);
         q->activate(q, 44100, 1, 4096);
         CHECK(state->save(p, &os) && state->load(q, &is), "the state with them");
         memset(back, 0, sizeof back);
         pat_of(q, 4, back);
         CHECK(!memcmp(pat + 0x14d8, back + 0x14d8, 800) && back[0x553] == 30, "the instance that loaded it has all thirty: %d", back[0x553]);
         pat_of(q, 5, back);
         CHECK(back[0x553] == 0, "and none in another pattern: %d", back[0x553]);
         done(q);
         {  /* 0.15.0: EMPTY RESET: the patterns, kits and settings as a new instance has them */
            const mx_panel_ext_t *px = p->get_extension(p, MX_PANEL_EXT);
            set(p, T(0, LEVEL), 55);
            render(p, 0, -1, 0);
            px->empty_reset(p);
            if (callbacks) { callbacks = 0; p->on_main_thread(p); }
            render(p, 0, -1, 0);
            pat_of(p, 4, back);
            CHECK(back[0x553] == 0 && !back[0xc0 + 7] && get(p, T(0, LEVEL)) == 127, "EMPTY RESET: the pattern's MIDI notes %d, its trigs %d, track 1's LEVEL %g", back[0x553], back[0xc0 + 7], get(p, T(0, LEVEL)));
            /* a key played while a trig is held in GRID RECORDING is the step's note and does not sound (measured on the unit) */
            px->button(p, XB_REC, true); px->button(p, XB_REC, false);
            px->button(p, XB_TRIG1, true);
            note_now(p, 0, 60, 1);
            render(p, 0, -1, 0);
            const double held = rms(0);
            note_now(p, 0, 60, 0);
            px->button(p, XB_TRIG1, false);
            px->button(p, XB_REC, true); px->button(p, XB_REC, false);
            render(p, 0, -1, 0);
            note_now(p, 0, 62, 1);
            render(p, 0, -1, 0);
            CHECK(held < 1e-6 && rms(0) > 1e-3, "a held trig takes the key: rms %g while held, %g after", held, rms(0));
            note_now(p, 0, 62, 0);
         }
         done(p);
      }
      {  /* 0.12.0: a user's DigiPRO waveform. Its dump is taken into the Digibank's place, DDRW plays and names it, the state
            keeps it, it goes out again as the same bytes, and erased the factory's wave is back */
         enum { PACKED = 2044 * 3 / 7 * 8, WHOLE = 14 + PACKED + 5 };
         static uint8_t w[2044 * 3], msg[WHOLE];
         static const uint8_t head[10] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, 0x5d, 1, 1, 5};   /* place 6 */
         const clap_plugin_t *host_p = p;   /* a new instance for this, as it starts */
         const clap_plugin_t *p = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
         (void)host_p;
         CHECK(p && p->init(p) && p->activate(p, 44100, 1, 4096), "create Mono Extra for the waveforms");
         const mx_panel_ext_t *px = p->get_extension(p, MX_PANEL_EXT);
         const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
         const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
         char text[64];
         int c[5], at = 0;
         size_t size = 0;
         unsigned sum = 0;
         for (int len = 1024; len >= 4; len /= 2) for (int i = 0; i < len; ++i, ++at) w[3 * at] = i < len / 2 ? 0x30 : 0xd0;   /* a square, at each of the ten levels */
         memcpy(msg, head, 10);
         memcpy(msg + 10, "TEST", 4);
         for (int i = 0; i < 2044 * 3; i += 7) {
            uint8_t *g = msg + 14 + i / 7 * 8;
            g[0] = 0;
            for (int j = 0; j < 7; ++j) { g[0] |= (uint8_t)((w[i + j] >> 7) << (6 - j)); g[1 + j] = w[i + j] & 0x7f; }
         }
         for (int i = 10; i < 14 + PACKED; ++i) sum += msg[i];
         msg[14 + PACKED] = (uint8_t)(sum >> 7 & 0x7f); msg[15 + PACKED] = (uint8_t)(sum & 0x7f);
         msg[16 + PACKED] = 0x1b69 >> 7; msg[17 + PACKED] = 0x1b69 & 0x7f; msg[18 + PACKED] = 0xf7;
         set(p, OWN + ROUTING, 2);
         set(p, OWN + AUTO, 0);
         set(p, O(0, MACHINE), DDRW);
         set(p, T(0, 0), 2 * 5);   /* WAV1: the sixth place */
         set(p, T(0, 1), 0);       /* MIX: the first voice alone */
         set(p, T(0, AMP_DEC), 127);
         note_now(p, 0, 60, 1);
         render(p, 0, -1, 0);
         render(p, 0, -1, 0);
         const double factory = rms(0);
         CHECK(px->waves && px->waves(p) == 0 && params->value_to_text(p, T(0, 0), 2 * 5, text, sizeof text) && strcmp(text, "TEST"), "the factory's wave in place 6: %s", text);
         px->sysex(p, msg, WHOLE, taken);
         CHECK(taken[6] == 1 && !taken[4] && px->waves(p) == 1, "a waveform's dump taken: %d, %d refused", taken[6], taken[4]);
         CHECK(params->value_to_text(p, T(0, 0), 2 * 5, text, sizeof text) && !strcmp(text, "TEST"), "the place reads its name: %s", text);
         render(p, 0, -1, 0);
         const double own = rms(0);
         CHECK(own > 1e-3 && fabs(own - factory) > 0.05 * factory, "DDRW plays the user's wave: rms %g, the factory's %g", own, factory);
         msg[20] ^= 1;
         px->sysex(p, msg, WHOLE, taken);
         CHECK(!taken[6] && taken[4] == 1, "a damaged one is refused: %d %d", taken[6], taken[4]);
         msg[20] ^= 1;
         uint8_t *back = px->sysex_out(p, XE_WAVES, &size, c);
         CHECK(back && c[4] == 1 && size == WHOLE && !memcmp(back, msg, WHOLE), "exported: the dump as it came, %zu bytes", size);
         free(back);
         Buffer a = {0};
         clap_ostream_t os = {&a, buf_write};
         clap_istream_t is = {&a, buf_read};
         const clap_plugin_t *q = listed->create_plugin(listed, &host, "works.reconstruction.monoextra");
         q->init(q);
         q->activate(q, 44100, 1, 4096);
         const mx_panel_ext_t *qx = q->get_extension(q, MX_PANEL_EXT);
         CHECK(state->save(p, &os) && state->load(q, &is) && qx->waves(q) == 1, "the state brings the waveform: %d", qx->waves(q));
         back = qx->sysex_out(q, XE_WAVES, &size, c);
         CHECK(back && size == WHOLE && !memcmp(back, msg, WHOLE), "the same bytes from the instance that loaded it");
         free(back);
         done(q);
         px->empty_reset(p);   /* 0.15.0: EMPTY RESET leaves the user's waveforms */
         if (callbacks) { callbacks = 0; p->on_main_thread(p); }
         CHECK(px->waves(p) == 1, "EMPTY RESET keeps the waveform: %d", px->waves(p));
         set(p, OWN + ROUTING, 2);
         set(p, OWN + AUTO, 0);
         set(p, O(0, MACHINE), DDRW);
         set(p, T(0, 0), 2 * 5);
         set(p, T(0, 1), 0);
         set(p, T(0, AMP_DEC), 127);
         note_now(p, 0, 60, 1);
         render(p, 0, -1, 0);
         render(p, 0, -1, 0);
         px->waves_erase(p);
         CHECK(px->waves(p) == 0 && params->value_to_text(p, T(0, 0), 2 * 5, text, sizeof text) && strcmp(text, "TEST"), "erased: the factory's name again: %s", text);
         render(p, 0, -1, 0);
         render(p, 0, -1, 0);   /* compare steady windows: the first still begins with the buffered user wave */
         CHECK(fabs(rms(0) - factory) < 0.02 * factory, "and its sound: %g, was %g", rms(0), factory);
         done(p);
      }
      done(p);
   }
   {  /* VO-6 on a track: its knobs' names, and it speaks */
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      clap_param_info_t pi;
      char text[64];
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      set(p, O(1, MACHINE), VO6);
      info(p, T(1, 4), &pi);
      CHECK(!strcmp(pi.name, "2 CONS") && params->value_to_text(p, T(1, 4), 64, text, sizeof text) && !strcmp(text, "N"), "VO-6 on track 2: %s at 64 reads %s", pi.name, text);
      CHECK(params->value_to_text(p, O(1, MACHINE), VO6, text, sizeof text) && !strcmp(text, "VO-6"), "its name in the list: %s", text);
      set(p, T(1, AMP_DEC), 127);
      render(p, 1, 48, 0);
      CHECK(loud() == 2 && tail(1) > 1e-3, "it speaks on its own output: outputs %x, %g", loud(), tail(1));
      done(p);
   }
   {  /* SID and the DigiPRO machines: their names, their lists' texts, and each sounds */
      static const char *const name[5] = {"SID 6581", "DPRO WAVE", "DPRO BBOX", "DPRO DDRW", "DPRO DENS"};
      const clap_plugin_t *p = create(44100);
      const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
      clap_param_info_t pi;
      char text[64];
      double v = 0;
      set(p, OWN + ROUTING, 2);
      set(p, OWN + AUTO, 0);
      for (int m = SID; m <= DENS; ++m) {
         set(p, O(1, MACHINE), m);
         CHECK(params->value_to_text(p, O(1, MACHINE), m, text, sizeof text) && !strcmp(text, name[m - SID]), "machine %d in the list: %s", m, text);
         set(p, T(1, AMP_DEC), 127);
         p->reset(p);
         render(p, 1, 48, 0);
         CHECK(loud() == 2 && (m == BBOX || tail(1) > 1e-4), "%s sounds on its own output: outputs %x, %g", name[m - SID], loud(), tail(1));   /* the drum of BBOX has ended by then */
      }
      set(p, O(1, MACHINE), SID);
      info(p, T(1, 3), &pi);
      CHECK(!strcmp(pi.name, "2 WAVE") && get(p, T(1, 2)) == 96 && get(p, T(1, 6)) == 64, "SID's knobs: %s, PWRS %g, MFRQ %g", pi.name, get(p, T(1, 2)), get(p, T(1, 6)));
      CHECK(params->value_to_text(p, T(1, 3), 25, text, sizeof text) && !strcmp(text, "TRI") && params->value_to_text(p, T(1, 3), 26, text, sizeof text) && !strcmp(text, "SAW")
            && params->value_to_text(p, T(1, 3), 127, text, sizeof text) && !strcmp(text, "NOIS"), "SID's WAVE reads as the unit's list: %s", text);
      CHECK(params->value_to_text(p, T(1, 4), 96, text, sizeof text) && !strcmp(text, "R+S") && params->value_to_text(p, T(1, 5), 64, text, sizeof text) && !strcmp(text, "PRCH")
            && params->value_to_text(p, T(1, 2), 96, text, sizeof text) && !strcmp(text, "ON"), "MOD, MSRC and PWRS too: %s", text);
      CHECK(params->text_to_value(p, T(1, 3), "MIX", &v) && v == 77 && params->text_to_value(p, T(1, 4), "sync", &v) && v == 64, "a list's entry typed: %g", v);
      set(p, O(1, MACHINE), DDRW);
      CHECK(params->value_to_text(p, T(1, 0), 2, text, sizeof text) && !strcmp(text, "HSIN") && params->value_to_text(p, T(1, 2), 127, text, sizeof text) && !strcmp(text, "FEM]"), "DDRW's waves by the Digibank's names: %s", text);
      set(p, O(1, MACHINE), WAVE);
      CHECK(params->value_to_text(p, T(1, 0), 127, text, sizeof text) && !strcmp(text, "S32") && params->value_to_text(p, T(1, 4), 43, text, sizeof text) && !strcmp(text, "SFRQ"), "WAVE's lists: %s", text);
      /* SID on track 2 following track 1's pitch (MSRC PRCH, MOD SYNC): another note on track 1 changes track 2's sound */
      set(p, O(1, MACHINE), SID);
      set(p, T(1, 4), 64); set(p, T(1, 5), 64); set(p, T(1, AMP_DEC), 127);
      double heard[2];
      for (int k = 0; k < 2; ++k) {
         p->reset(p);
         note_now(p, 0, 36 + 19 * k, 1);
         render(p, 1, 48, 0);
         heard[k] = tail(1);
      }
      CHECK(heard[0] > 1e-4 && heard[1] > 1e-4 && fabs(heard[0] - heard[1]) > 1e-6, "SID synced to the track before it: %g and %g", heard[0], heard[1]);
      done(p);
   }
   for (int t = 0; t <= 3; t += 3) {
      timing_test(44100, 48, t, t ? 0 : 32, false);
      timing_test(48000, 140, t, t ? 0 : 32, false);
      timing_test(96000, 280, t, t ? 0 : 32, false);
   }
   timing_test(44100, 48, 0, 16, true);   /* 6xMONO takes B's previous block */
   {  /* another rate */
      const clap_plugin_t *p = create(48000);
      const clap_plugin_latency_t *latency = p->get_extension(p, CLAP_EXT_LATENCY);
      CHECK(latency->get(p) == 140, "latency at 48 kHz: %u", latency->get(p));
      render(p, 2, 48, 0);
      CHECK(loud() == 3, "48 kHz: outputs %x", loud());
      done(p);
   }
   puts("PASS: the parameters, channels, outputs, NEIBOR, input, machines, MULTI TRIG, MULTI ENV, TRIG POS, KIT > TRIG, the pattern, TRANSPOSE, the joystick, swing, slide, the arpeggiators, the mutes, POLY, the kit memory, kit and pattern SysEx, the SysEx import, state and rates");
   return 0;
}
