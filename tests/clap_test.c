/* Loads the built bundle like a host and checks what the core test cannot:
 * the wrapper around mono_track.h. usage: clap_test "build/Mono Extra.clap"
 *  - the bundle offers the fifteen machines, each with 80 parameters and the
 *    eight remote-control pages (SYN AMP FILT EFX LFO1 LFO2 LFO3 TRACK)
 *  - every machine's state round trip, which no other machine loads
 *  - the FX machines: their ports, defaults and latency; each passes its input
 *    at 44.1 and 48 kHz with no note; INP at 0 silences it; a note reopens the
 *    AMP; RINGMOD's EXT takes the sidechain; no input buffer is silence; POLY
 *  - a note sounds and its release fades, at 44.1 and 48 kHz, and the latency
 *    is reported
 *  - each section is in the signal path: EQ, filter, DIST, SRR, delay, LEVEL
 *  - key tracking opens the low-pass for high notes only when LP KEY is on
 *  - it is on by default on every machine; an effect starts on note 0, where it changes nothing, and one saved before
 *    0.15.0 on C4, for good
 *  - an LFO on page FILT moves the sound, and a second LFO aimed at the first
 *    one's DPTH changes that movement
 *  - LFO list knobs show their entries, and DEST names follow PAGE
 *  - SPD's text has the LFO's cycle beside the number, by MULT and the host's tempo and bar, and the host
 *    is told when it changes; a typed cycle picks the SPD for the MULT there is
 *  - DTIM's has the echo's distance, of DTIM rounded as the delay does; a typed one picks the nearest DTIM
 *  - the FX machines' knobs have what they do in Hz, ms, dB and so on (test_core measures that it is true); such a
 *    text typed picks the nearest value; the host hears of DEP's when DEL moves; the setting hides them all
 *  - AMP, FILT and LEVEL likewise on every machine: HOLD and PORT by the host's tempo and bar, WDTH from BASE, BASE and
 *    WDTH in Hz or, with the key tracking, to the note
 *  - EFX and the synth machines' SYN likewise, DWID from DBAS; DPTH's and ADD's reach on PTCH, by DEST and WAVE
 *  - state round trip, rejected bad states, parameter text round trip, states of
 *    0.1.0, 0.2.0 and 0.4 (16 steps), 0.5 and 0.6 to 0.8.3 (no editor size)
 *  - the editor's size in the state: kept, fitted, and left out of presets
 *  - POLY: one note equals mono, a chord is the sum of its notes, a seventh steals
 *  - the MIDI TRIG switches
 *  - trigs play no note: they restart the filter envelope and LFOs and end locks
 *  - locks, trigless locks, MIDI notes ending locks (and the switch), stop
 *  - a host position that rounds backward does not play a step twice
 *  - 64 steps: a step past the length never plays; a short length wraps; the four
 *    speeds; a start in the middle of the song finds its step at that length
 *  - patterns: PATTERN BANK's, NUMBER's and CHANGE's texts; version 10 states, version 9's PATTERN split into the two,
 *    refused bad ones, the oldest version that holds the state; a change waits for the end, and takes the next pattern's
 *    length and speed there; asked back, it does not happen; PATTERN CHANGE at NOW; a start, a jump or a stop take it at
 *    once; BANK set on the first sample a start plays; NUMBER within a bank, and both; their modulation */
#include <clap/clap.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); exit(1); } } while (0)
#define NPARAM 81
#define V8PARAM 78   /* the parameters states hold before version 9 */
#define V9PARAM 80   /* and in version 9: PATTERN (A01-H16) and AT ONCE */
#define PAT (8 + 8 * V8PARAM)
#define WIDTH (PAT + 10 + 64 * 56)   /* the editor's, two bytes */
#define STATE_SIZE (WIDTH + 2)
#define PAT_BYTES (10 + 64 * 56)
#define N 88200
enum { SYN = 0, AMP = 8, FILT = 16, EFX = 24, DTIM = 27, LFO = 32, LEVEL = 56, LPKEY, HPKEY, BEND, MTUNE, POLY, TRIG_SYN, TRIG_FILT, TRIG_LFO, LOCK_END, ASSIGN,   /* ASSIGN: VEL 1, VEL 2, KEY 1, KEY 2, each PAGE DEST ADD */
       BANK = ASSIGN + 12, PAT_NOW, NUMBER };
#define MACHINES 21
static const char *const ids[MACHINES] = {"sin", "nois", "saw", "puls", "ens", "fmstat", "fmpar", "fmdyn",
   "thru", "reverb", "chorus", "dynamix", "ringmod", "phaser", "flanger", "vo6", "sid", "wave", "bbox", "ddrw", "dens"};
#define FX0 8   /* the first FX machine */
#define FX1 15  /* one past the last */
#define IS_FX(m) ((m) >= FX0 && (m) < FX1)

typedef union { clap_event_header_t h; clap_event_param_value_t v; clap_event_param_mod_t mo; clap_event_note_t n; } Event;
typedef struct { clap_input_events_t api; Event v[NPARAM + 4]; uint32_t n; } Events;
static uint32_t ev_size(const clap_input_events_t *e) { return ((const Events *)e->ctx)->n; }
static const clap_event_header_t *ev_get(const clap_input_events_t *e, uint32_t i) { return &((const Events *)e->ctx)->v[i].h; }
static const void *host_ext(const clap_host_t *h, const char *id) { (void)h; (void)id; return NULL; }
static void host_cb(const clap_host_t *h) { (void)h; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "test", "", "", "1", host_ext, host_cb, host_cb, host_cb};
static const clap_plugin_factory_t *factory;
/* a host that counts what it is told: request_callback, and the rescans its main thread then gets */
static int callbacks, text_rescans, value_rescans;
static void c_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; text_rescans += (f & CLAP_PARAM_RESCAN_TEXT) != 0; value_rescans += (f & CLAP_PARAM_RESCAN_VALUES) != 0; }
static void c_clear(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static const clap_host_params_t c_params = {c_rescan, c_clear, host_cb};
static const void *c_ext(const clap_host_t *h, const char *id) { (void)h; return !strcmp(id, CLAP_EXT_PARAMS) ? &c_params : NULL; }
static void c_callback(const clap_host_t *h) { (void)h; ++callbacks; }
static const clap_host_t counter = {CLAP_VERSION_INIT, NULL, "counter", "", "", "1", c_ext, host_cb, host_cb, c_callback};
/* One block at a tempo and time signature (0: the host sends none); the text rescans that followed. */
static int at_tempo(const clap_plugin_t *p, double bpm, int num, int den) {
   static float l[64], r[64];
   float *data[2] = {l, r};
   clap_audio_buffer_t o;
   memset(&o, 0, sizeof o);
   o.data32 = data;
   o.channel_count = 2;
   clap_event_transport_t tr;
   memset(&tr, 0, sizeof tr);
   tr.flags = (bpm ? CLAP_TRANSPORT_HAS_TEMPO : 0) | (num ? CLAP_TRANSPORT_HAS_TIME_SIGNATURE : 0);
   tr.tempo = bpm;
   tr.tsig_num = (uint16_t)num;
   tr.tsig_denom = (uint16_t)den;
   clap_process_t pr;
   memset(&pr, 0, sizeof pr);
   pr.frames_count = 64;
   pr.steady_time = -1;
   pr.transport = &tr;
   pr.audio_outputs = &o;
   pr.audio_outputs_count = 1;
   callbacks = text_rescans = value_rescans = 0;
   CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   if (callbacks) p->on_main_thread(p);
   CHECK(!value_rescans && text_rescans <= 1, "%d value rescans, %d text rescans", value_rescans, text_rescans);
   return text_rescans;
}

typedef struct { uint8_t data[32768]; uint64_t size, pos; } Buffer;   /* a state with up to eight patterns */
static int64_t buf_write(const clap_ostream_t *s, const void *p, uint64_t n) { Buffer *b = s->ctx; if (b->size + n > sizeof b->data) return -1; memcpy(b->data + b->size, p, n); b->size += n; return (int64_t)n; }
static int64_t buf_read(const clap_istream_t *s, void *p, uint64_t n) { Buffer *b = s->ctx; if (n > b->size - b->pos) n = b->size - b->pos; memcpy(p, b->data + b->pos, n); b->pos += n; return (int64_t)n; }

static const clap_plugin_t *create(int m) {
   char id[64];
   snprintf(id, sizeof id, "works.reconstruction.monoextra.%s", ids[m]);
   const clap_plugin_t *p = factory->create_plugin(factory, &host, id);
   CHECK(p && p->init(p), "create %s", id);
   return p;
}
typedef struct { int id; double v; } Set;
static void set_params(const clap_plugin_t *p, const Set *set, int n) {
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   for (int i = 0; i < n; ++i)
      ev.v[ev.n++].v = (clap_event_param_value_t){{sizeof ev.v[0].v, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)set[i].id, NULL, -1, -1, -1, -1, set[i].v};
   params->flush(p, &ev.api, NULL);
}
/* A note from frame 100 for `hold` frames (none for key -1), at this velocity; the output, frame by frame.
 * in_l/in_r and ext_l/ext_r, when set, are the input and the sidechain. */
static double note_vel = 1.0;
static float *in_l, *in_r, *ext_l, *ext_r;
static struct { int at[2]; double amount[2]; } lv_mod = {{-1, -1}, {0, 0}};   /* the host's modulation of TRK LV at these frames */
static void render(int m, const Set *set, int nset, int key, int hold, double rate, float *l, float *r, int frames) {
   const clap_plugin_t *p = create(m);
   set_params(p, set, nset);
   CHECK(p->activate(p, rate, 1, 512) && p->start_processing(p), "activate");
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   clap_event_transport_t tr;
   memset(&tr, 0, sizeof tr);
   tr.flags = CLAP_TRANSPORT_HAS_TEMPO;
   tr.tempo = 120;
   for (int at = 0; at < frames; at += 512) {
      const int n = frames - at < 512 ? frames - at : 512;
      ev.n = 0;
      if (key >= 0 && at <= 100 && 100 < at + n)
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, (uint32_t)(100 - at), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, (int16_t)key, note_vel};
      if (key >= 0 && at <= 100 + hold && 100 + hold < at + n)
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, (uint32_t)(100 + hold - at), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_OFF, 0}, -1, 0, 0, (int16_t)key, 0.0};
      for (int i = 0; i < 2; ++i)
         if (lv_mod.at[i] >= at && lv_mod.at[i] < at + n)
            ev.v[ev.n++].mo = (clap_event_param_mod_t){{sizeof ev.v[0].mo, (uint32_t)(lv_mod.at[i] - at), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_MOD, 0}, LEVEL, NULL, -1, -1, -1, -1, lv_mod.amount[i]};
      float *data[2] = {l + at, r + at};
      clap_audio_buffer_t out;
      memset(&out, 0, sizeof out);
      out.data32 = data;
      out.channel_count = 2;
      float *idata[2][2] = {{in_l ? in_l + at : NULL, in_r ? in_r + at : NULL}, {ext_l ? ext_l + at : NULL, ext_r ? ext_r + at : NULL}};
      clap_audio_buffer_t ins[2];
      memset(ins, 0, sizeof ins);
      for (int k = 0; k < 2; ++k) { ins[k].data32 = idata[k]; ins[k].channel_count = 2; }
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = (uint32_t)n;
      pr.steady_time = -1;
      pr.transport = &tr;
      pr.audio_outputs = &out;
      pr.audio_outputs_count = 1;
      pr.audio_inputs = ins;
      pr.audio_inputs_count = in_l ? (ext_l ? 2 : 1) : 0;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   p->stop_processing(p);
   p->deactivate(p);
   p->destroy(p);
   for (int i = 0; i < frames; ++i) CHECK(isfinite(l[i]) && isfinite(r[i]), "not finite at %d", i);
}
static double rms(const float *x, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += x[i] * x[i]; return sqrt(s / (b - a)); }
static double diff(const float *x, const float *y, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += (x[i] - y[i]) * (x[i] - y[i]); return sqrt(s / (b - a)); }
/* The level of the signal's movement: the spread of short-time RMS values. */
static double wobble(const float *x, int a, int b) {
   double lo = 1e9, hi = 0;
   for (int i = a; i + 1024 <= b; i += 1024) { const double v = rms(x, i, i + 1024); lo = v < lo ? v : lo; hi = v > hi ? v : hi; }
   return hi - lo;
}

typedef struct { int at, key, on; } Sched;
typedef struct { int step, id, v; } LockAt;
/* trig: FILT and LFO trigs (and trigless), as states before version 11 had; amp, off, pitches and chords make it version 11. */
typedef struct { int step, key; } StepNote;
typedef struct { uint64_t trig; LockAt lock[4]; int nlock, stop_at, wobble; double bpm; int length, speed; double start;
                 uint64_t amp, off, none; StepNote note[8]; int nnote; StepNote chord[4]; int nchord; } Pattern;

/* Runs a schedule of notes, with an optional pattern on a playing transport from beat 0. */
/* A version 11 state of a fresh one's parameters with pattern A01: masks AMP, FILT, LFO, NOTE OFF, trigless (FILT, LFO and
 * trigless are trig's, trigless AMP's too), length, speed, pitches, chords, locks. */
#define P11 (5 * 8 + 2 + 64 * (1 + 5 + 56))
static Buffer v11(const clap_plugin_t *p, const Pattern *pat) {
   Buffer b = {{0}, 0, 0}, v = {{0}, 0, 0};
   clap_ostream_t os = {&b, buf_write};
   CHECK(((const clap_plugin_state_t *)p->get_extension(p, CLAP_EXT_STATE))->save(p, &os) && b.size >= 8 + 8 * V8PARAM, "save");
   memcpy(v.data, b.data, 8 + 8 * V8PARAM);
   v.data[7] = 11;
   const double zero = 0;
   for (int i = V8PARAM; i < NPARAM; ++i) memcpy(v.data + 8 + 8 * i, &zero, 8);
   uint8_t *q = v.data + 8 + 8 * NPARAM;
   q[3] = 1;
   q[4] = 0;   /* A01 */
   q += 5;
   const uint64_t m[5] = {pat->amp, pat->trig, pat->trig, pat->off, pat->trig | pat->amp | pat->none};
   for (int k = 0; k < 5; ++k)
      for (int i = 0; i < 8; ++i) q[8 * k + i] = (uint8_t)(m[k] >> (8 * i));
   q[40] = (uint8_t)(pat->length ? pat->length : 16);
   q[41] = (uint8_t)pat->speed;
   memset(q + 42, 0xff, 64 * 6);
   memset(q + 42 + 64 * 6, 0xff, 64 * 56);
   for (int i = 0; i < pat->nnote; ++i) q[42 + pat->note[i].step] = (uint8_t)pat->note[i].key;
   for (int i = 0; i < pat->nchord; ++i) {
      uint8_t *c = q + 42 + 64 + 5 * pat->chord[i].step;
      while (*c != 0xff) ++c;
      *c = (uint8_t)pat->chord[i].key;
   }
   for (int i = 0; i < pat->nlock; ++i) q[42 + 64 * 6 + pat->lock[i].step * 56 + pat->lock[i].id] = (uint8_t)pat->lock[i].v;
   v.size = (uint64_t)(q + P11 - v.data);
   return v;
}
static void schedule(int m, const Set *set, int nset, const Sched *notes, int nnotes, const Pattern *pat, float *l, float *r, int frames) {
   const clap_plugin_t *p = create(m);
   set_params(p, set, nset);
   if (pat) {
      Buffer b = {{0}, 0, 0};
      clap_ostream_t os = {&b, buf_write};
      clap_istream_t is = {&b, buf_read};
      const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
      CHECK(st->save(p, &os) && b.size == STATE_SIZE, "save");
      if (pat->amp || pat->off || pat->none || pat->nnote || pat->nchord) b = v11(p, pat);
      else {
         uint8_t *q = b.data + PAT;
         for (int i = 0; i < 8; ++i) q[i] = (uint8_t)(pat->trig >> (8 * i));
         q[8] = (uint8_t)(pat->length ? pat->length : 16);
         q[9] = (uint8_t)pat->speed;
         for (int i = 0; i < pat->nlock; ++i) q[10 + pat->lock[i].step * 56 + pat->lock[i].id] = (uint8_t)pat->lock[i].v;
      }
      CHECK(st->load(p, &is), "load pattern");
   }
   CHECK(p->activate(p, 44100, 1, 512) && p->start_processing(p), "activate");
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   clap_event_transport_t tr;
   memset(&tr, 0, sizeof tr);
   tr.tempo = pat && pat->bpm > 0 ? pat->bpm : 120;
   for (int at = 0; at < frames; at += 256) {
      const int n = frames - at < 256 ? frames - at : 256;
      ev.n = 0;
      for (int i = 0; i < nnotes; ++i)
         if (notes[i].at >= at && notes[i].at < at + n)
            ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, (uint32_t)(notes[i].at - at), CLAP_CORE_EVENT_SPACE_ID, (uint16_t)(notes[i].on ? CLAP_EVENT_NOTE_ON : CLAP_EVENT_NOTE_OFF), 0}, -1, 0, 0, (int16_t)notes[i].key, 1.0};
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO;
      if (pat && (!pat->stop_at || at < pat->stop_at)) {
         tr.flags |= CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
         /* wobble: each block's position off by +/- that many samples, as a host's rounding can leave it */
         const double shifted = at + (pat->wobble ? (at / 256 & 1 ? -pat->wobble : pat->wobble) : 0);
         tr.song_pos_beats = (clap_beattime)llround((pat->start + shifted * (tr.tempo / 60.0 / 44100.0)) * CLAP_BEATTIME_FACTOR);
      }
      float *data[2] = {l + at, r + at};
      clap_audio_buffer_t out;
      memset(&out, 0, sizeof out);
      out.data32 = data;
      out.channel_count = 2;
      float *idata[2] = {in_l ? in_l + at : NULL, in_r ? in_r + at : NULL};
      clap_audio_buffer_t inb;
      memset(&inb, 0, sizeof inb);
      inb.data32 = idata;
      inb.channel_count = 2;
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = (uint32_t)n;
      pr.steady_time = -1;
      pr.transport = &tr;
      pr.audio_outputs = &out;
      pr.audio_outputs_count = 1;
      pr.audio_inputs = &inb;
      pr.audio_inputs_count = in_l ? 1 : 0;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   p->stop_processing(p);
   p->deactivate(p);
   p->destroy(p);
   for (int i = 0; i < frames; ++i) CHECK(isfinite(l[i]) && isfinite(r[i]), "not finite at %d", i);
}
/* Patterns, in a version 9, 10 or 11 state made from a fresh one's: each its number, trigs, length, speed and up to two locks.
 * A trig is FILT and LFO before version 11; in 11 it is AMP, FILT and LFO with no pitch, so it ends locks.
 * want is the pattern asked for, 0-127: version 9's PATTERN, version 10's 16 x BANK + NUMBER. */
typedef struct { int k; uint64_t trig; int length, speed; LockAt lock[2]; int nlock; } Pat;
static Buffer state(const clap_plugin_t *p, int version, double want, double now, const Pat *pats, int npat) {
   Buffer b = {{0}, 0, 0}, v = {{0}, 0, 0};
   clap_ostream_t os = {&b, buf_write};
   CHECK(((const clap_plugin_state_t *)p->get_extension(p, CLAP_EXT_STATE))->save(p, &os) && b.size >= 8 + 8 * V8PARAM, "save");
   memcpy(v.data, b.data, 8 + 8 * V8PARAM);   /* the parameters that every version since 5 has there */
   v.data[7] = (uint8_t)version;
   const double bank = floor(want / 16), number = fmod(want, 16);
   memcpy(v.data + 8 + 8 * BANK, version == 9 ? &want : &bank, 8);   /* little-endian doubles, as the plug-in writes them */
   memcpy(v.data + 8 + 8 * PAT_NOW, &now, 8);
   if (version >= 10) memcpy(v.data + 8 + 8 * NUMBER, &number, 8);
   uint8_t *q = v.data + 8 + 8 * (version == 9 ? V9PARAM : NPARAM);
   q[3] = (uint8_t)npat;
   q += 4;
   const int masks = version == 11 ? 5 : 1, lock = masks * 8 + 2 + (version == 11 ? 64 * 6 : 0);
   for (int j = 0; j < npat; ++j, q += 1 + lock + 64 * 56) {
      q[0] = (uint8_t)pats[j].k;
      for (int m = 0; m < masks; ++m)
         for (int i = 0; i < 8; ++i) q[1 + 8 * m + i] = (uint8_t)(m == 3 ? 0 : pats[j].trig >> (8 * i));   /* 11: all but NOTE OFF */
      q[1 + 8 * masks] = (uint8_t)(pats[j].length ? pats[j].length : 16);
      q[2 + 8 * masks] = (uint8_t)pats[j].speed;
      memset(q + 1 + 8 * masks + 2, 0xff, lock - 8 * masks - 2 + 64 * 56);
      for (int i = 0; i < pats[j].nlock; ++i) q[1 + lock + pats[j].lock[i].step * 56 + pats[j].lock[i].id] = (uint8_t)pats[j].lock[i].v;
   }
   v.size = (uint64_t)(q - v.data);
   return v;
}
/* What a host does to the pattern: id BANK, NUMBER or PAT_NOW sets it at that frame, -1 modulates BANK by v, -2 NUMBER. */
typedef struct { int at, id; double v; } Move;
typedef struct { const Pat *pats; int npat; double want, now; const Move *moves; int nmoves; int jump_at; double jump_to; int stop_at, restart_at; } Song;
/* A note from frame 100 and a transport playing from beat 0, as a song says: jumps, stops and pattern moves on block starts. */
static void play(const Set *set, int nset, const Song *song, float *l, int frames) {
   const clap_plugin_t *p = create(2);
   set_params(p, set, nset);
   Buffer v = state(p, 11, song->want, song->now, song->pats, song->npat);
   clap_istream_t is = {&v, buf_read};
   CHECK(((const clap_plugin_state_t *)p->get_extension(p, CLAP_EXT_STATE))->load(p, &is), "load the patterns");
   CHECK(p->activate(p, 44100, 1, 512) && p->start_processing(p), "activate");
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   clap_event_transport_t tr;
   memset(&tr, 0, sizeof tr);
   tr.tempo = 120;
   static float right[4 * N];
   for (int at = 0; at < frames; at += 256) {
      const int n = frames - at < 256 ? frames - at : 256;
      ev.n = 0;
      for (int i = 0; i < song->nmoves; ++i) {
         const Move *mv = &song->moves[i];
         if (mv->at < at || mv->at >= at + n) continue;
         const clap_event_header_t h = {mv->id < 0 ? sizeof(clap_event_param_mod_t) : sizeof(clap_event_param_value_t), (uint32_t)(mv->at - at), CLAP_CORE_EVENT_SPACE_ID,
                                        (uint16_t)(mv->id < 0 ? CLAP_EVENT_PARAM_MOD : CLAP_EVENT_PARAM_VALUE), 0};
         if (mv->id < 0) ev.v[ev.n++].mo = (clap_event_param_mod_t){h, mv->id == -1 ? BANK : NUMBER, NULL, -1, -1, -1, -1, mv->v};
         else ev.v[ev.n++].v = (clap_event_param_value_t){h, (clap_id)mv->id, NULL, -1, -1, -1, -1, mv->v};
      }
      if (at <= 100 && 100 < at + n)
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, (uint32_t)(100 - at), CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 48, 1.0};
      for (uint32_t i = 1; i < ev.n; ++i)   /* in time order */
         for (uint32_t j = i; j > 0 && ev.v[j].h.time < ev.v[j - 1].h.time; --j) { const Event t = ev.v[j]; ev.v[j] = ev.v[j - 1]; ev.v[j - 1] = t; }
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO;
      if (!(song->stop_at && at >= song->stop_at && at < song->restart_at)) {
         tr.flags |= CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE;
         const double beat = song->jump_at && at >= song->jump_at ? song->jump_to + (at - song->jump_at) / 22050.0 : at / 22050.0;
         tr.song_pos_beats = (clap_beattime)llround(beat * CLAP_BEATTIME_FACTOR);
      }
      float *data[2] = {l + at, right + at};
      clap_audio_buffer_t out;
      memset(&out, 0, sizeof out);
      out.data32 = data;
      out.channel_count = 2;
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = (uint32_t)n;
      pr.steady_time = -1;
      pr.transport = &tr;
      pr.audio_outputs = &out;
      pr.audio_outputs_count = 1;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   p->stop_processing(p);
   p->deactivate(p);
   p->destroy(p);
}
/* A running effect's level for a tone in both sides, over the last half of 0.6 s; a note first, if key is not -1, and its release. */
static float tone_out[26460];
static double tone(const clap_plugin_t *p, double hz, int key) {
   static float x[26460], right[26460];
   for (int i = 0; i < 26460; ++i) x[i] = hz ? (float)(0.1 * sin(2 * M_PI * hz * i / 44100)) : 0.3f;   /* 0: a constant */
   Events ev = {{NULL, ev_size, ev_get}, {{{0}}}, 0};
   ev.api.ctx = &ev;
   for (int at = 0; at < 26460; at += 441) {
      ev.n = 0;
      if (key >= 0 && (at == 0 || at == 4410))
         ev.v[ev.n++].n = (clap_event_note_t){{sizeof ev.v[0].n, 0, CLAP_CORE_EVENT_SPACE_ID, (uint16_t)(at ? CLAP_EVENT_NOTE_OFF : CLAP_EVENT_NOTE_ON), 0}, -1, 0, 0, (int16_t)key, 1.0};
      float *data[2] = {tone_out + at, right + at}, *in[2] = {x + at, x + at};
      clap_audio_buffer_t o, i;
      memset(&o, 0, sizeof o); o.data32 = data; o.channel_count = 2;
      memset(&i, 0, sizeof i); i.data32 = in; i.channel_count = 2;
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = 441; pr.steady_time = -1;
      pr.audio_outputs = &o; pr.audio_outputs_count = 1;
      pr.audio_inputs = &i; pr.audio_inputs_count = 1;
      pr.in_events = &ev.api;
      CHECK(p->process(p, &pr) == CLAP_PROCESS_CONTINUE, "process");
   }
   double s = 0, c = 0;
   for (int i = 13230; i < 26460; ++i) { s += tone_out[i] * sin(2 * M_PI * hz * i / 44100); c += tone_out[i] * cos(2 * M_PI * hz * i / 44100); }
   return 20 * log10(hypot(s, c) / 6615 / 0.1 + 1e-9);
}
static int crossings(const float *x, int a, int b) { int n = 0; for (int i = a + 1; i < b; ++i) n += x[i - 1] < 0 && x[i] >= 0; return n; }

static float base_l[N], base_r[N], l[N], r[N];

int main(int argc, char **argv) {
   CHECK(argc > 1, "usage");
   char home[1024], settings[1200], folder[1200];   /* the editor's settings are the test's own */
   snprintf(home, sizeof home, "%s/mt_clap_test.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
   CHECK(mkdtemp(home) && !setenv("HOME", home, 1), "the test's HOME");
   snprintf(folder, sizeof folder, "mkdir -p '%s/Library/Application Support'", home);
   snprintf(settings, sizeof settings, "%s/Library/Application Support/Mono Extra.settings", home);
   char path[1024];
   const char *dot = strrchr(argv[1], '/');
   snprintf(path, sizeof path, "%s/Contents/MacOS/Mono Extra", argv[1]);
   (void)dot;
   void *lib = dlopen(path, RTLD_NOW);
   CHECK(lib, "dlopen %s", dlerror());
   const clap_plugin_entry_t *entry = dlsym(lib, "clap_entry");
   CHECK(entry && entry->init(path), "entry");
   factory = entry->get_factory("works.reconstruction.monoextra.tracks");
   CHECK(factory && factory->get_plugin_count(factory) == MACHINES + 2, "twenty-one machines that sound, GND GND, which makes none (0.10.0), and SUPER (tests/super_test.c)");

   static const char *const pages[8] = {"SYN", "AMP", "FILT", "EFX", "LFO1", "LFO2", "LFO3", "TRACK"};
   for (int m = 0; m < MACHINES; ++m) {
      const clap_plugin_t *p = create(m);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      const clap_plugin_remote_controls_t *rc = p->get_extension(p, CLAP_EXT_REMOTE_CONTROLS);
      CHECK(pa && pa->count(p) == NPARAM, "parameters");
      { clap_param_info_t li; CHECK(pa->get_info(p, LEVEL, &li) && li.default_value == 127, "TRK LV's default: %g", li.default_value); }   /* the user's, 2026-12-04 */
      CHECK(rc && rc->count(p) == 8, "remote pages");
      for (uint32_t i = 0; i < 8; ++i) {
         clap_remote_controls_page_t pg;
         CHECK(rc->get(p, i, &pg) && !strcmp(pg.page_name, pages[i]), "page %u", i);
         for (int k = 0; k < 8; ++k) {
            const clap_id id = pg.param_ids[k];
            if (i == 7 && k >= 6) { CHECK(id == (clap_id)(k == 6 ? BANK : NUMBER), "track page slot %d: %u", k, id); continue; }
            if (id == CLAP_INVALID_ID) { CHECK(i == 0, "only SYN has gaps"); continue; }
            clap_param_info_t info;
            CHECK(pa->get_info(p, id, &info) && !(info.flags & CLAP_PARAM_IS_HIDDEN), "page %u knob %d", i, k);
            CHECK(id == (i < 7 ? 8 * i + k : LEVEL + (unsigned)k), "page %u knob %d is id %u", i, k, id);
         }
      }
      char text[CLAP_NAME_SIZE];
      for (uint32_t i = 0; i < NPARAM; ++i) {   /* every value's text reads back to the same text, as the editor's typing needs */
         clap_param_info_t info;
         CHECK(pa->get_info(p, i, &info), "info");
         const bool dest = (i >= LFO && i < LEVEL && (i - LFO) % 8 == 1) || (i >= ASSIGN && i < BANK && (i - ASSIGN) % 3 == 1);
         double page_hi = 0;
         if (dest) { clap_param_info_t pi; CHECK(pa->get_info(p, i - 1, &pi), "page info"); page_hi = pi.max_value; }
         for (int pg = 0; pg <= page_hi; ++pg) {   /* DEST's names come from its PAGE */
            if (dest) set_params(p, &(Set){(int)i - 1, pg}, 1);
            for (int t = 0; t <= 16 * 127; ++t) {
               const double v = info.min_value + (info.max_value - info.min_value) * t / (16 * 127);
               const double x = info.flags & CLAP_PARAM_IS_STEPPED ? round(v) : v;
               char back[CLAP_NAME_SIZE];
               double y;
               CHECK(pa->value_to_text(p, i, x, text, sizeof text), "to text");
               CHECK(!((text[0] == '+' || text[0] == '-') && text[1] == '0' && strspn(text + 1, "0.") == strcspn(text + 1, " ")), "param %u at %g: a signed zero '%s'", i, x, text);
               CHECK(pa->text_to_value(p, i, text, &y), "from text %u '%s'", i, text);
               CHECK(pa->value_to_text(p, i, y, back, sizeof back) && !strcmp(text, back), "machine %d param %u: '%s' -> '%s'", m, i, text, back);
            }
         }
         if (dest) { clap_param_info_t pi; pa->get_info(p, i - 1, &pi); set_params(p, &(Set){(int)i - 1, pi.default_value}, 1); }
      }
      {   /* the state round trip, into a fresh instance; another machine refuses it */
         set_params(p, (Set[]){{SYN + 3, 99}, {AMP + 3, 17}, {LFO + 5, 3}, {LPKEY, 1}}, 4);
         Buffer b = {{0}, 0, 0};
         clap_ostream_t os = {&b, buf_write};
         clap_istream_t is = {&b, buf_read};
         const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
         CHECK(st->save(p, &os) && b.size == STATE_SIZE, "machine %d save", m);
         const clap_plugin_t *q = create(m);
         const clap_plugin_params_t *pq = q->get_extension(q, CLAP_EXT_PARAMS);
         CHECK(((const clap_plugin_state_t *)q->get_extension(q, CLAP_EXT_STATE))->load(q, &is), "machine %d load", m);
         for (uint32_t i = 0; i < NPARAM; ++i) {
            double x, y;
            CHECK(pa->get_value(p, i, &x) && pq->get_value(q, i, &y) && x == y, "machine %d param %u after load", m, i);
         }
         q->destroy(q);
         const clap_plugin_t *o = create((m + 1) % 15);
         b.pos = 0;
         CHECK(!((const clap_plugin_state_t *)o->get_extension(o, CLAP_EXT_STATE))->load(o, &is), "machine %d's state loads into %d", m, (m + 1) % 15);
         o->destroy(o);
      }
      p->destroy(p);
   }

   /* the LFO lists and DEST names */
   {
      const clap_plugin_t *p = create(2);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      char t[CLAP_NAME_SIZE];
      CHECK(pa->value_to_text(p, LFO + 3, 10, t, sizeof t) && !strcmp(t, "RND"), "wave list: %s", t);
      {   /* ENS's PCH2-4 read as intervals, and typed semitones pick the nearest one */
         const clap_plugin_t *e = create(4);
         const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
         static const struct { double v; const char *text; } pch[] = {{0, "-12 st"}, {63, "OFF"}, {127, "+12 st"}, {20, "-7.02 st (2/3)"}, {64, "+1 st"}, {104, "+7.02 st (3/2)"}};
         for (unsigned i = 0; i < sizeof pch / sizeof pch[0]; ++i)
            CHECK(pe->value_to_text(e, SYN + 1, pch[i].v, t, sizeof t) && !strcmp(t, pch[i].text), "PCH3 %g: %s", pch[i].v, t);
         double v;
         CHECK(pe->text_to_value(e, SYN, "+7", &v) && pe->value_to_text(e, SYN, v, t, sizeof t) && !strcmp(t, "+7 st"), "typed +7: %s", t);
         CHECK(pe->text_to_value(e, SYN, "7.02", &v) && pe->value_to_text(e, SYN, v, t, sizeof t) && !strcmp(t, "+7.02 st (3/2)"), "typed 7.02: %s", t);
         CHECK(pe->text_to_value(e, SYN, "off", &v) && pe->value_to_text(e, SYN, v, t, sizeof t) && !strcmp(t, "OFF"), "typed off: %s", t);
         CHECK(pe->value_to_text(e, SYN + 3, 20, t, sizeof t) && !strcmp(t, "20.0 (pulse 16%)"), "WAVE from saw to pulse: %s", t);
         CHECK(pe->text_to_value(e, SYN, "3/2", &v) && pe->value_to_text(e, SYN, v, t, sizeof t) && !strcmp(t, "+7.02 st (3/2)"), "typed 3/2: %s", t);
         CHECK(pe->value_to_text(e, SYN + 4, 64, t, sizeof t) && !strcmp(t, "0.0 (50.0%)"), "ENS PW is bipolar: %s", t);
         e->destroy(e);
      }
      {   /* DYN's 1VEN starts from 1VOL, and 1FEN goes by 1FRQ's ratio */
         const clap_plugin_t *e = create(7);
         const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
         set_params(e, (Set[]){{SYN + 2, 32}, {SYN, 32}}, 2);
         CHECK(pe->value_to_text(e, SYN + 3, 64, t, sizeof t) && !strcmp(t, "0.0 (\xe2\x88\x92" "12.0 dB)"), "1VEN at 1VOL 32: %s", t);
         CHECK(pe->value_to_text(e, SYN + 1, 127, t, sizeof t) && !strcmp(t, "+63.0 (+2.43 kHz)"), "1FEN at 1FRQ 32: %s", t);
         e->destroy(e);
      }
      {   /* the SYN knobs the unit shows as words or ratios */
         static const struct { int machine, id; double v; const char *text; } shown[] = {
            {1, SYN + 2, 63, "OFF"}, {1, SYN + 2, 64, "ON"}, {3, SYN + 6, 64, "ON"}, {3, SYN + 4, 64, "0.0 (50.0%)"},
            {5, SYN, 60, "1/2"}, {5, SYN, 27, "5/32"}, {5, SYN + 4, 5, "1/32"}, {5, SYN + 4, 127, "4"}, {6, SYN + 2, 85, "1.25"},
            {7, SYN, 0, "0.0"}, {7, SYN, 1, "1/64"}, {7, SYN, 3, ".046"}, {7, SYN, 64, "1.0"}, {7, SYN, 96, "1.5"}, {7, SYN, 71, "1.10"},
            {7, SYN, 127, "2.0"}, {7, SYN + 4, 2, ".001"}, {7, SYN + 4, 24, "9/64"}, {7, SYN + 4, 74, "1.33"}, {7, SYN + 4, 127, "4.0"},
            {7, SYN + 1, 64, "0.0 (0 Hz)"}, {7, SYN + 3, 60, "-4.0 (\xe2\x88\x92" "2.5 dB)"},
         };
         static const struct { int machine, id; const char *typed, *text; } typed[] = {
            {5, SYN, "3/16", "3/16"}, {5, SYN, "1.3", "1.25"}, {6, SYN + 4, "0.2", "3/16"}, {7, SYN, "1.5", "1.5"}, {7, SYN, ".3", ".300"},
            {7, SYN + 4, "9/64", "9/64"}, {7, SYN + 4, "2", "2.0"}, {7, SYN + 4, "4", "4.0"}, {1, SYN + 2, "on", "ON"},
            {7, SYN + 1, "+0.0", "0.0 (0 Hz)"}, {7, SYN + 1, "-0", "0.0 (0 Hz)"}, {7, SYN + 1, "-0.04", "0.0 (0 Hz)"}, {7, SYN + 1, "-0.06", "-0.1 (\xe2\x88\x92" "0.01 Hz)"},
            {7, SYN, ".000", ".000"}, {7, SYN + 4, ".000", ".000"}, {7, SYN, ".125", ".125"}, {7, SYN, "1/8", "1/8"}, {7, SYN, "0", "0.0"},
         };
         for (unsigned i = 0; i < sizeof shown / sizeof shown[0]; ++i) {
            const clap_plugin_t *e = create(shown[i].machine);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            CHECK(pe->value_to_text(e, shown[i].id, shown[i].v, t, sizeof t) && !strcmp(t, shown[i].text), "machine %d knob %d at %g: %s", shown[i].machine, shown[i].id, shown[i].v, t);
            e->destroy(e);
         }
         for (unsigned i = 0; i < sizeof typed / sizeof typed[0]; ++i) {
            const clap_plugin_t *e = create(typed[i].machine);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            double v;
            CHECK(pe->text_to_value(e, typed[i].id, typed[i].typed, &v) && pe->value_to_text(e, typed[i].id, v, t, sizeof t) && !strcmp(t, typed[i].text), "machine %d knob %d typed %s: %s", typed[i].machine, typed[i].id, typed[i].typed, t);
            e->destroy(e);
         }
      }
      CHECK(pa->value_to_text(p, LFO, 1, t, sizeof t) && !strcmp(t, "SYNT"), "page list: %s", t);
      CHECK(pa->value_to_text(p, LFO + 3, 8, t, sizeof t) && !strcmp(t, "RMP"), "wave list: %s", t);
      CHECK(pa->value_to_text(p, LFO + 2, 4, t, sizeof t) && !strcmp(t, "HALF"), "trig list: %s", t);
      CHECK(pa->value_to_text(p, LFO + 4, 6, t, sizeof t) && !strcmp(t, "64X"), "mult list: %s", t);
      CHECK(pa->value_to_text(p, LFO + 1, 3, t, sizeof t) && !strcmp(t, "1OCT"), "PTCH dest: %s", t);
      set_params(p, (Set[]){{LFO, 3}}, 1);
      CHECK(pa->value_to_text(p, LFO + 1, 0, t, sizeof t) && !strcmp(t, "BASE"), "FILT dest: %s", t);
      set_params(p, (Set[]){{LFO, 1}}, 1);
      CHECK(pa->value_to_text(p, LFO + 1, 2, t, sizeof t) && !strcmp(t, "UNIX"), "SYN dest: %s", t);
      set_params(p, (Set[]){{LFO, 6}}, 1);
      CHECK(pa->value_to_text(p, LFO + 1, 7, t, sizeof t) && !strcmp(t, "DPTH"), "LFO dest: %s", t);
      set_params(p, (Set[]){{LFO, 8}}, 1);
      CHECK(pa->value_to_text(p, LFO + 1, 0, t, sizeof t) && !strcmp(t, "LEN"), "MIDI dest: %s", t);
      /* SPD: the number, then the LFO's cycle of 512 / (SPD x MULT) beats */
      {
         const clap_plugin_t *c = factory->create_plugin(factory, &counter, "works.reconstruction.monoextra.fmstat");
         CHECK(c && c->init(c) && c->activate(c, 48000, 1, 64) && c->start_processing(c), "create");
         const clap_plugin_params_t *pc = c->get_extension(c, CLAP_EXT_PARAMS);
         double v;
         CHECK(pc->get_value(c, LFO + 5, &v) && pc->value_to_text(c, LFO + 5, v, t, sizeof t) && !strcmp(t, "64 (2 bars)"), "SPD reads %s", t);
         set_params(c, (Set[]){{LFO + 4, 6}}, 1);
         CHECK(pc->value_to_text(c, LFO + 5, 127, t, sizeof t) && !strcmp(t, "127 (31.8 Hz)"), "before the host sends a tempo: %s", t);
         static const struct { double spd, mult, bpm; int num, den; const char *text; } shown[] = {
            {32, 0, 120, 4, 4, "32 (4 bars)"}, {64, 1, 120, 4, 4, "64 (1 bar)"}, {64, 3, 120, 4, 4, "64 (1/4)"}, {64, 5, 120, 4, 4, "64 (1/16)"},
            {96, 4, 120, 4, 4, "96 (1/8T)"}, {96, 1, 120, 4, 4, "96 (1/1T)"}, {85, 3, 120, 4, 4, "85 (\u22483/16)"}, {60, 3, 120, 4, 4, "60 (\u22481/4 +7%)"},
            {68, 3, 120, 4, 4, "68 (\u22481/4 \u22126%)"}, {100, 0, 120, 4, 4, "100 (1.28 bars)"}, {3, 0, 120, 4, 4, "3 (\u224842.7 bars)"}, {1, 0, 120, 4, 4, "1 (128 bars)"},
            {127, 0, 120, 4, 4, "127 (\u22481.01 bars)"}, {0, 6, 120, 4, 4, "0 (stopped)"}, {63.6, 3, 120, 4, 4, "64 (1/4)"},
            /* from 12 Hz on, at the LFO's own tempo of 30 to 300 */
            {95, 5, 120, 4, 4, "95 (\u22481/16T +1%)"}, {96, 5, 120, 4, 4, "96 (12.0 Hz)"}, {127, 6, 120, 4, 4, "127 (31.8 Hz)"}, {96, 5, 119, 4, 4, "96 (1/16T)"},
            {64, 5, 180, 4, 4, "64 (12.0 Hz)"}, {127, 6, 400, 4, 4, "127 (79.4 Hz)"}, {127, 6, 20, 4, 4, "127 (\u22481/64 +1%)"}, {127, 6, 46, 4, 4, "127 (12.2 Hz)"}, {127, 6, 0, 4, 4, "127 (31.8 Hz)"},
            /* the bar is the host's; below it, notes */
            {64, 0, 120, 3, 4, "64 (\u22482.67 bars)"}, {64, 1, 120, 3, 4, "64 (\u22481.33 bars)"}, {64, 2, 120, 3, 4, "64 (1/2)"}, {85, 1, 120, 3, 4, "85 (\u22481 bar)"},
            {64, 2, 120, 2, 4, "64 (1 bar)"}, {64, 0, 120, 2, 4, "64 (4 bars)"}, {64, 1, 120, 7, 8, "64 (\u22481.14 bars)"}, {64, 1, 120, 8, 4, "64 (1/1)"}, {85, 0, 120, 8, 4, "85 (\u22480.75 bars)"}, {64, 1, 120, 0, 0, "64 (1 bar)"},
         };
         for (unsigned i = 0; i < sizeof shown / sizeof shown[0]; ++i) {
            at_tempo(c, shown[i].bpm, shown[i].num, shown[i].den);
            set_params(c, (Set[]){{LFO + 8 + 4, shown[i].mult}}, 1);
            CHECK(pc->value_to_text(c, LFO + 8 + 5, shown[i].spd, t, sizeof t) && !strcmp(t, shown[i].text), "SPD %g MULT %g at %g, %d/%d: '%s', not '%s'",
                  shown[i].spd, shown[i].mult, shown[i].bpm, shown[i].num, shown[i].den, t, shown[i].text);
         }
         /* every SPD's text reads back as that SPD, at every MULT, tempo and bar */
         for (int bar = 2; bar <= 4; ++bar)
            for (int bpm = 60; bpm <= 240; bpm += 60)
               for (int mult = 0; mult < 7; ++mult) {
                  at_tempo(c, bpm, bar, 4);
                  set_params(c, (Set[]){{LFO + 4, mult}}, 1);
                  for (int k = 0; k < 128; ++k)
                     CHECK(pc->value_to_text(c, LFO + 5, k, t, sizeof t) && pc->text_to_value(c, LFO + 5, t, &v) && v == k, "SPD %d reads back from '%s' as %g", k, t, v);
               }
         /* a cycle typed into the host: the SPD for the MULT there is, where it reaches */
         static const struct { int mult; const char *typed; double spd; } typed[] = {
            {3, "1/4", 64}, {4, "1/4", 32}, {2, "1/4", 127}, {1, "1/4", -1}, {3, "3/16", 85}, {3, "1/4.", 43}, {3, "1/4d", 43}, {4, "1/8T", 96}, {4, "1/8t", 96}, {4, "1/12", 96}, {0, "2 bars", 64}, {0, "1bar", 127},
            {1, "1 BAR", 64}, {0, "1.5 bars", 85}, {4, "5 Hz", 80}, {4, "5hz", 80}, {6, "1/64", 127}, {6, "1/65", -1}, {0, "128 bars", 1}, {0, "256 bars", 1}, {0, "257 bars", -1}, {0, "1.001 bars", 127}, {0, "0.997 bars", -1}, {3, "64", 64}, {3, "64 (1/8)", 64},
            {3, "200", 127}, {3, "1/4x", -1}, {3, "4 barz", -1}, {3, "1/0", -1}, {3, "1/", -1}, {3, "-1/4", -1}, {3, "0 Hz", -1}, {3, "nan Hz", -1}, {3, "inf bars", -1}, {3, "1/4 ", 64}, {3, "fast", -1}, {3, "", -1}};
         at_tempo(c, 120, 4, 4);
         for (unsigned i = 0; i < sizeof typed / sizeof typed[0]; ++i) {
            set_params(c, (Set[]){{LFO + 16 + 4, typed[i].mult}}, 1);
            v = -1;
            const bool ok = pc->text_to_value(c, LFO + 16 + 5, typed[i].typed, &v);
            CHECK(ok ? v == typed[i].spd : typed[i].spd == -1, "typed '%s' at %dX: %g, not %g", typed[i].typed, 1 << typed[i].mult, ok ? v : -1, typed[i].spd);   /* -1: refused; 128 is 127's */
         }
         at_tempo(c, 60, 3, 4);
         set_params(c, (Set[]){{LFO + 4, 0}}, 1);
         CHECK(pc->text_to_value(c, LFO + 5, "5 Hz", &v) == false, "5 Hz at 60 BPM and 1X");
         set_params(c, (Set[]){{LFO + 4, 5}}, 1);
         CHECK(pc->text_to_value(c, LFO + 5, "5 Hz", &v) && v == 80, "5 Hz at 60 BPM and 32X: %g", v);
         set_params(c, (Set[]){{LFO + 4, 0}}, 1);
         CHECK(pc->text_to_value(c, LFO + 5, "2 bars", &v) && v == 85, "2 bars of 3/4: %g", v);
         /* other parameters do not read notes as cycles */
         CHECK(pc->text_to_value(c, FILT + 2, "1/4", &v) && v == 0.25, "HPQ typed 1/4: %g", v);
         CHECK(pc->text_to_value(c, LFO + 6, "1/4", &v) && v == 6, "INTL typed 1/4: %g", v);   /* INTL's cycle is a note value, 1.4976 / INTL whole notes */
         /* the host is told when the text changes by itself, and only then */
         CHECK(at_tempo(c, 120, 4, 4) == 1, "the bar changed");
         CHECK(at_tempo(c, 120, 4, 4) == 0, "nothing changed");
         /* INTL: its cycle at the tempo; the main OS's timer takes a step more at each turn, which the text has too */
         CHECK(pc->value_to_text(c, LFO + 6, 127, t, sizeof t) && !strcmp(t, "127 (27.9 ms)"), "INTL 127 at 120 BPM: %s", t);
         CHECK(pc->value_to_text(c, LFO + 6, 0, t, sizeof t) && !strcmp(t, "0 (off)"), "INTL 0: %s", t);
         CHECK(pc->text_to_value(c, LFO + 6, "27.9 ms", &v) && v == 127 && pc->text_to_value(c, LFO + 6, "off", &v) && v == 0, "INTL typed 27.9 ms: %g", v);
         for (int on = 1; on >= 0; --on) {   /* so the host is told when the tempo moves, a few times a second at most */
            set_params(c, (Set[]){{LFO + 6, on ? 6 : 0}}, 1);
            for (int i = 0; i < 200; ++i) at_tempo(c, 120, 4, 4);   /* what was due before */
            int asked = 0;
            for (int i = 0; i < 200; ++i) asked += at_tempo(c, i & 1 ? 121 : 120, 4, 4);
            CHECK(on ? asked > 0 && asked < 20 : !asked, "INTL %d: asked %d times in 200 tempo changes", on ? 6 : 0, asked);
         }
         set_params(c, (Set[]){{LFO + 4, 0}, {LFO + 8 + 4, 0}, {LFO + 16 + 4, 0}}, 3);
         at_tempo(c, 120, 4, 4);
         CHECK(at_tempo(c, 140, 4, 4) == 0, "no LFO reads in Hz");
         CHECK(at_tempo(c, 140, 3, 4) == 1, "3/4");
         CHECK(at_tempo(c, 140, 6, 8) == 0, "6/8 is as long");
         for (int l = 0; l < 3; ++l) {
            callbacks = text_rescans = 0;
            set_params(c, (Set[]){{LFO + 8 * l + 4, 6}}, 1);
            CHECK(callbacks == 1, "MULT changed LFO%d's SPD text", l + 1);
            c->on_main_thread(c);
            CHECK(text_rescans == 1, "a rescan of the texts");
            CHECK(at_tempo(c, 150, 6, 8) == 1 && at_tempo(c, 150, 6, 8) == 0, "LFO%d reads in Hz", l + 1);
            CHECK(at_tempo(c, 60, 6, 8) == 1 && at_tempo(c, 50, 6, 8) == 0 && at_tempo(c, 150, 6, 8) == 1, "LFO%d leaves Hz and returns", l + 1);
            set_params(c, (Set[]){{LFO + 8 * l + 4, 0}}, 1);
            at_tempo(c, 140, 6, 8);
         }
         callbacks = 0;
         set_params(c, (Set[]){{LFO + 5, 3}, {LFO + 7, 9}, {AMP, 3}, {DTIM, 3}, {DTIM, 64}}, 5);
         CHECK(!callbacks, "a value's own text is no news");
         /* SPD takes a length in ms as well */
         at_tempo(c, 120, 4, 4);
         set_params(c, (Set[]){{LFO + 4, 3}}, 1);
         CHECK(pc->text_to_value(c, LFO + 5, "500 ms", &v) && v == 64, "500 ms at 8X: %g", v);

         /* DTIM: the number, then how far apart the echoes are, (DTIM + 1) / 256 of a whole note */
         CHECK(pc->get_value(c, DTIM, &v) && pc->value_to_text(c, DTIM, v, t, sizeof t) && !strcmp(t, "64.0 (\u22481/4 +2%)"), "DTIM reads %s", t);
         static const struct { double v, bpm; int num, den; const char *text; } echo[] = {
            {63, 120, 4, 4, "63.0 (1/4)"}, {127, 120, 4, 4, "127.0 (1/2)"}, {31, 120, 4, 4, "31.0 (1/8)"}, {15, 120, 4, 4, "15.0 (1/16)"}, {7, 120, 4, 4, "7.0 (1/32)"},
            {3, 120, 4, 4, "3.0 (1/64)"}, {95, 120, 4, 4, "95.0 (3/8)"}, {47, 120, 4, 4, "47.0 (3/16)"}, {23, 120, 4, 4, "23.0 (3/32)"},
            {20, 120, 4, 4, "20.0 (\u22481/8T \u22122%)"}, {42, 120, 4, 4, "42.0 (\u22481/4T +1%)"}, {84, 120, 4, 4, "84.0 (\u22481/2T)"}, {126, 120, 4, 4, "126.0 (\u22481/2 \u22121%)"}, {55, 120, 4, 4, "55.0 (\u22481/4 \u221212%)"},
            /* as the delay rounds it: the number does not round past where the next one's echo begins */
            {63.4, 120, 4, 4, "63.4 (1/4)"}, {63.46, 120, 4, 4, "63.4 (1/4)"}, {63.4999, 120, 4, 4, "63.4 (1/4)"}, {63.5, 120, 4, 4, "63.5 (\u22481/4 +2%)"}, {62.5, 120, 4, 4, "62.5 (1/4)"}, {62.46, 120, 4, 4, "62.4 (\u22481/4 \u22122%)"},
            {63.44, 120, 4, 4, "63.4 (1/4)"}, {0.46, 30, 4, 4, "0.4 (1/256)"}, {-1, 30, 4, 4, "0.0 (1/256)"}, {126.97, 120, 4, 4, "127.0 (1/2)"}, {300, 120, 4, 4, "127.0 (1/2)"},
            /* under 30 ms, at the delay's own tempo of 30 to 300 */
            {2, 120, 4, 4, "2.0 (23.4 ms)"}, {0, 120, 4, 4, "0.0 (7.8 ms)"}, {2, 94, 4, 4, "2.0 (29.9 ms)"}, {2, 93, 4, 4, "2.0 (3/256)"}, {0, 30, 4, 4, "0.0 (1/256)"}, {0, 20, 4, 4, "0.0 (1/256)"},
            {7, 250, 4, 4, "7.0 (1/32)"}, {7, 251, 4, 4, "7.0 (29.9 ms)"}, {0, 300, 4, 4, "0.0 (3.1 ms)"}, {0, 400, 4, 4, "0.0 (3.1 ms)"}, {1, 30, 4, 4, "1.0 (1/128)"}, {4, 60, 4, 4, "4.0 (\u22481/32T \u22126%)"},
            /* a bar is the host's */
            {127, 120, 2, 4, "127.0 (1 bar)"}, {126, 120, 2, 4, "126.0 (\u22480.99 bars)"}, {63, 120, 2, 4, "63.0 (1/4)"}, {127, 120, 1, 4, "127.0 (2 bars)"}, {63, 120, 1, 4, "63.0 (1 bar)"}, {64, 120, 1, 4, "64.0 (\u22481.02 bars)"}, {127, 120, 3, 4, "127.0 (1/2)"}, {127, 120, 0, 0, "127.0 (1/2)"}};
         for (unsigned i = 0; i < sizeof echo / sizeof echo[0]; ++i) {
            at_tempo(c, echo[i].bpm, echo[i].num, echo[i].den);
            CHECK(pc->value_to_text(c, DTIM, echo[i].v, t, sizeof t) && !strcmp(t, echo[i].text), "DTIM %g at %g, %d/%d: '%s', not '%s'", echo[i].v, echo[i].bpm, echo[i].num, echo[i].den, t, echo[i].text);
         }
         /* every text reads back as a value with the same echo and the same text */
         for (int bar = 1; bar <= 4; ++bar)
            for (int bpm = 30; bpm <= 300; bpm += 90) {
               at_tempo(c, bpm, bar, 4);
               for (int k = 0; k <= 127 * 100; ++k) {
                  char back[CLAP_NAME_SIZE];
                  const double was = k / 100.0;
                  CHECK(pc->value_to_text(c, DTIM, was, t, sizeof t) && pc->text_to_value(c, DTIM, t, &v) && fabs(v - was) < 0.1001 && floor(v + 0.5) == floor(was + 0.5) &&
                        pc->value_to_text(c, DTIM, v, back, sizeof back) && !strcmp(t, back), "DTIM %g reads back from '%s' as %g", was, t, v);
               }
            }
         /* a length typed: the nearest DTIM, where there is one */
         static const struct { const char *typed; double dtim; } echoes[] = {
            {"1/4", 63}, {"1/8", 31}, {"1/8T", 20}, {"1/8t", 20}, {"1/12", 20}, {"1/8.", 47}, {"1/8d", 47}, {"3/16", 47}, {"1/2", 127}, {"1/256", 0}, {"1/128", 1}, {"1/512", 0}, {"1/513", -1}, {"3/8", 95}, {"1/4T", 42},
            {"1/1", -1}, {"3/2", -1}, {"0.5 bars", 127}, {"1 bar", -1}, {"1/4 ", 63}, {"500 ms", 63}, {"500ms", 63}, {"500 MS", 63}, {"1000 ms", 127}, {"1003 ms", 127}, {"1004 ms", -1}, {"4 ms", 0}, {"3 ms", -1}, {"2 Hz", 63},
            {"64", 64}, {"63.5", 63.5}, {"64.0 (1/8)", 64}, {"200", 127}, {"-5", 0}, {"1/4x", -1}, {"4 barz", -1}, {"1/0", -1}, {"1/", -1}, {"-1/4", -1}, {"0 ms", -1}, {"-9 ms", -1}, {"nan ms", -1}, {"inf ms", -1}, {"1e-320 ms", -1}, {"5 msx", -1}, {"slow", -1}, {"", -1}};
         at_tempo(c, 120, 4, 4);
         for (unsigned i = 0; i < sizeof echoes / sizeof echoes[0]; ++i) {
            v = -1;
            const bool ok = pc->text_to_value(c, DTIM, echoes[i].typed, &v);
            CHECK(ok ? v == echoes[i].dtim && !signbit(v) : echoes[i].dtim == -1, "DTIM typed '%s': %g, not %g", echoes[i].typed, ok ? v : -1, echoes[i].dtim);   /* -1: refused */
         }
         at_tempo(c, 60, 2, 4);
         CHECK(pc->text_to_value(c, DTIM, "1 bar", &v) && v == 127 && pc->text_to_value(c, DTIM, "500 ms", &v) && v == 31, "at 60 BPM in 2/4: %g", v);
         at_tempo(c, 20, 4, 4);
         CHECK(pc->text_to_value(c, DTIM, "4000 ms", &v) && v == 127, "4 s at 20 BPM, which the delay takes as 30: %g", v);
         /* the host is told of the tempo only while DTIM reads in ms, and of the bar always */
         at_tempo(c, 120, 4, 4);
         CHECK(at_tempo(c, 140, 4, 4) == 0, "DTIM 64 does not read in ms");
         CHECK(at_tempo(c, 140, 3, 4) == 1, "3/4");
         set_params(c, (Set[]){{DTIM, 7}}, 1);
         CHECK(at_tempo(c, 200, 3, 4) == 0 && at_tempo(c, 251, 3, 4) == 1 && at_tempo(c, 260, 3, 4) == 1 && at_tempo(c, 260, 3, 4) == 0 && at_tempo(c, 200, 3, 4) == 1 && at_tempo(c, 180, 3, 4) == 0, "DTIM 7 reads in ms from 251 BPM on");
         c->stop_processing(c);
         c->deactivate(c);
         c->destroy(c);
      }
      /* the FX machines' knobs in real units: 0, 32, 64, 96 and 127 */
      {
#define M "\xe2\x88\x92"
#define PM "\xc2\xb1"
#define DEG "\xc2\xb0"
         static const struct { int machine, id; const char *text[5]; } unit[] = {
            {9, 0, {"400 ms", "718 ms", "1.29 s", "2.31 s", "4.00 s"}},
            {9, 2, {"0 ms", "92.9 ms", "372 ms", "836 ms", "off"}},
            {9, 4, {"15.5 Hz", "104 Hz", "693 Hz", "4.25 kHz", "9.76 kHz"}},
            {9, 5, {"15.5 Hz", "104 Hz", "695 Hz", "4.70 kHz", "open"}},
            {10, 0, {"0.36 ms", "5.99 ms", "11.6 ms", "17.2 ms", "22.7 ms"}},
            {10, 1, {PM "0 ms", PM "2.81 ms", PM "5.62 ms", PM "8.44 ms", PM "11.2 ms"}},   /* DEL is 64 */
            {10, 2, {"stopped", "0.12 Hz", "0.50 Hz", "1.12 Hz", "1.97 Hz"}},
            {10, 4, {M "0.8%", M "25.8%", M "50.8%", M "75.8%", M "100%"}},
            {10, 5, {"0" DEG, "22" DEG, "45" DEG, "68" DEG, "89" DEG}},
            {10, 6, {"15.5 Hz", "104 Hz", "695 Hz", "4.70 kHz", "open"}},
            {11, 0, {"0.25 ms", "0.94 ms", "3.54 ms", "13.3 ms", "48.0 ms"}},
            {11, 1, {"2.5 ms rise", "7.0 ms rise", "19 ms rise", "54 ms rise", "145 ms rise"}},
            {11, 2, {M "75.3 dB", M "57.2 dB", M "39.1 dB", M "21.1 dB", M "3.6 dB"}},
            {11, 4, {"1.00:1", "1.33:1", "1.99:1", "3.95:1", "85.6:1"}},
            {11, 5, {"0.0 dB", "+24.6 dB", "+36.2 dB", "+43.2 dB", "+48.0 dB"}},
            {11, 6, {"0.25 ms", "0.94 ms", "3.54 ms", "13.3 ms", "48.0 ms"}},
            {13, 0, {"0 Hz", "4.52 kHz", "11.0 kHz", "17.5 kHz", "21.9 kHz"}},
            {13, 2, {"stopped", "2.00 Hz", "8.00 Hz", "18.0 Hz", "31.5 Hz"}},
            {13, 4, {M "100%", M "50.0%", "0.0%", "+50.0%", "+98.4%"}},
            {13, 5, {"0" DEG, "45" DEG, "90" DEG, "135" DEG, "179" DEG}},
            {14, 0, {"0.05 ms", "5.85 ms", "11.6 ms", "17.4 ms", "23.0 ms"}},
            {14, 1, {PM "0 ms", PM "2.90 ms", PM "5.80 ms", PM "8.71 ms", PM "11.5 ms"}},
            {14, 2, {"stopped", "2.00 Hz", "8.00 Hz", "18.0 Hz", "31.5 Hz"}},
            {14, 4, {M "99.0%", M "50.3%", "0.0%", "+50.3%", "+99.0%"}},
            {14, 5, {"0" DEG, "45" DEG, "90" DEG, "135" DEG, "179" DEG}},
            {9, 3, {"0.0%", "25.0%", "50.0%", "75.0%", "99.2%"}}, {10, 3, {"0.0%", "25.0%", "50.0%", "75.0%", "99.2%"}},   /* MIX: the wet's share */
            {11, 3, {"0.0%", "25.0%", "50.0%", "75.0%", "99.2%"}}, {13, 3, {"0.0%", "25.0%", "50.0%", "75.0%", "99.2%"}},
            {14, 3, {"0.0%", "25.0%", "50.0%", "75.0%", "99.2%"}}, {12, 3, {"0.0%", "25.2%", "50.4%", "75.6%", "100%"}},   /* RINGMOD's: of 127 */
            {13, 1, {"0 oct", "0.93 oct", "1.96 oct", "3.33 oct", "8.64 oct"}},   /* DEP: the middle notch's sweep, CNTR 64 */
            {9, 1, {"open", "3.0\xe2\x80\x93" "6.3k", "888\xe2\x80\x93" "2.8k", "293\xe2\x80\x93" "1.5k", "106\xe2\x80\x93" "821 Hz"}},   /* DAMP: its lines' corners */
            {12, 0, {"sine", "tri 50%", "tri", "sqr 50%", "sqr 98%"}}, {12, 1, {"0.0%", "25.2%", "50.4%", "75.6%", "100%"}},   /* RINGMOD's WAVE and EXT */
         };
         static const char *const inp[5] = {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "+7.0 dB", "+11.9 dB"};
         static const double at[5] = {0, 32, 64, 96, 127};
         static const unsigned bipolar[7] = {0, 0, 0x80, 0x80, 0x80, 0x91, 0x90};   /* as the unit writes them */
         bool has[7][8] = {{false}};
         const int units = sizeof unit / sizeof unit[0];
         for (int i = 0; i < units + 7; ++i) {
            const int m = i < units ? unit[i].machine : FX0 + i - units, id = i < units ? unit[i].id : 7;
            const clap_plugin_t *e = create(m);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            has[m - FX0][id] = true;
            for (int k = 0; k < 5; ++k) {
               char want[64], back[CLAP_NAME_SIZE];
               double v = -1;
               const char *text = i < units ? unit[i].text[k] : inp[k];
               const double n = at[k] - (bipolar[m - FX0] >> id & 1 ? 64 : 0);
               snprintf(want, sizeof want, bipolar[m - FX0] >> id & 1 && n ? "%+.1f (%s)" : "%.1f (%s)", n, text);
               CHECK(pe->value_to_text(e, id, at[k], t, sizeof t) && !strcmp(t, want), "machine %d knob %d at %g: '%s', not '%s'", m, id, at[k], t, want);
               CHECK(pe->text_to_value(e, id, text, &v) && pe->value_to_text(e, id, v, back, sizeof back) && strstr(back, text), "machine %d knob %d typed '%s': %g, '%s'", m, id, text, v, back);
            }
            e->destroy(e);
         }
         for (int m = 0; m < MACHINES; ++m) {   /* every one of SYN, AMP, FILT and EFX: which have one */
            const clap_plugin_t *e = create(m);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            for (int id = 0; id < LFO; ++id) {
               CHECK(pe->value_to_text(e, id, 20, t, sizeof t), "text");
               const bool ens = (m == 4 || m == 20) && id < 3;   /* the intervals of ENS and of DENS */
               for (int k = 0; k <= 1270 && !ens && id != DTIM && (id < 8 || m == 0); ++k) {   /* three digits, also where they round up */
                  static const char *const four[] = {"(10.00 ", "(100.0 m", "(100.0 H", "(1000 m", "(1000 H", "(10.00:"};
                  char u[CLAP_NAME_SIZE];
                  CHECK(pe->value_to_text(e, id, k / 10.0, u, sizeof u), "text");
                  char *pm = strstr(u, PM);
                  if (pm) memmove(pm, pm + 2, strlen(pm + 2) + 1);
                  for (int n = 0; n < 6; ++n) CHECK(!strstr(u, four[n]), "machine %d knob %d: '%s'", m, id, u);
               }
               const bool page = id >= AMP && id != FILT + 2 && id != FILT + 3;   /* HPQ and LPQ depend on the sounding cutoff */
               static const uint8_t late[6] = {0xeb, 0xc3, 0xa6, 0x33, 0xfa, 0xe0};   /* VO-6, SID, WAVE, BBOX, DDRW and DENS */
               static const uint8_t synth[8] = {0x80, 0x83, 0xf7, 0xbf, 0xf8, 0xee, 0xea, 0xee};   /* all but STON, PWRS, the ratios and intervals */
               CHECK(ens || !strchr(t, '(') == !(page || (IS_FX(m) && id < 8 && has[m - FX0][id]) || (!IS_FX(m) && id < 8 && (m >= 15 ? late[m - 15] : synth[m]) >> id & 1)), "machine %d knob %d: '%s'", m, id, t);
            }
            e->destroy(e);
         }
         static const struct { int machine, id; double v; const char *text; } between[] = {   /* slow rates as periods; whole steps; tenths */
            {1, 7, 96, "+32.0 (+100 ct)"},
            {15, 0, 64, "64.0 (375 Hz)"}, {15, 1, 64, "64.0 (1.16 kHz)"}, {15, 3, 32, "32.0 (25.0% noise)"}, {15, 5, 64, "64.0 (unused)"}, {15, 6, 32, "32.0 (unused)"},
            {16, 0, 0, "0.0 (50.0%)"}, {16, 0, 64, "64.0 (0.0%)"}, {16, 0, 96, "96.0 (25.0%)"}, {16, 1, 64, "64.0 (1.35 Hz)"}, {16, 6, 64, "0.0 (523 Hz)"},
            {17, 1, 64, "64.0 (50.0%)"}, {17, 2, 64, "64.0 (0.67 Hz)"}, {17, 5, 0, "0.0 (off)"}, {17, 5, 64, "64.0 (51.0 Hz)"},
            {18, 0, 32, "32.0 (" M "12.0 st)"}, {18, 1, 127, "127.0 (49.6%)"}, {18, 4, 0, "0.0 (1 hit)"}, {18, 4, 3, "3.0 (4 hits)"}, {18, 4, 127, "127.0 (loop)"}, {18, 5, 64, "64.0 (15.6 ms)"},
            {19, 1, 64, "0.0 (50.4%)"}, {19, 3, 0, "0.0 (0.4 ms)"}, {19, 3, 32, "32.0 (≈1/2 +3%)"}, {19, 4, 32, "32.0 (13 bits)"}, {19, 5, 96, "96.0 (" M "40/+41 ct)"}, {19, 6, 64, "64.0 (10 bits)"},
            {13, 2, 1, "1.0 (598 s)"}, {13, 2, 4, "4.0 (32.3 s)"}, {13, 2, 7.2, "7.2 (0.10 Hz)"}, {13, 2, 7, "7.0 (10.5 s)"}, {10, 2, 2, "2.0 (stopped)"}, {10, 2, 3, "3.0 (1195 s)"},
            {13, 2, 50.6, "50.6 (5.00 Hz)"}, {13, 2, 50.649, "50.6 (5.00 Hz)"}, {13, 2, -3, "0.0 (stopped)"}, {13, 2, 200, "127.0 (31.5 Hz)"},
            {11, 0, 64.9, "64.9 (3.54 ms)"}, {11, 0, 64.94, "64.9 (3.54 ms)"}, {11, 0, 64.96, "64.9 (3.54 ms)"}, {11, 0, 64.99999, "64.9 (3.54 ms)"}, {11, 0, 64.999999, "65.0 (3.68 ms)"}, {11, 0, 65, "65.0 (3.68 ms)"},
            {9, 4, 64.96, "64.9 (693 Hz)"}, {9, 5, 64.96, "64.9 (695 Hz)"}, {10, 6, 64.96, "64.9 (695 Hz)"}, {11, 1, 64.96, "64.9 (19 ms rise)"}, {11, 6, 64.96, "64.9 (3.54 ms)"},
            {9, 5, 116, "116.0 (21.6 kHz)"}, {9, 5, 117, "117.0 (open)"}, {9, 0, 65, "65.0 (1.29 s)"}, {9, 0, 65.96, "65.9 (1.29 s)"}, {9, 0, 66, "66.0 (1.34 s)"}, {9, 2, 126.4, "126.4 (1.45 s)"}, {9, 2, 126.5, "126.5 (off)"},
            {13, 0, 64.02, "0.0 (11.0 kHz)"}, {13, 0, 63.9, "-0.1 (11.0 kHz)"}, {8, 7, 0.1, "0.1 (" M "112.2 dB)"}, {14, 0, 0.1, "0.1 (0.07 ms)"},
         };
         for (unsigned i = 0; i < sizeof between / sizeof between[0]; ++i) {
            const clap_plugin_t *e = create(between[i].machine);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            CHECK(pe->value_to_text(e, between[i].id, between[i].v, t, sizeof t) && !strcmp(t, between[i].text), "machine %d knob %d at %g: '%s', not '%s'", between[i].machine, between[i].id, between[i].v, t, between[i].text);
            e->destroy(e);
         }
         static const struct { int machine, id; const char *typed; double v; } typed[] = {   /* -1: refused */
            {15, 3, "50% noise", 64}, {15, 6, "-6 dB", -1}, {16, 0, "25%", 32}, {16, 0, "51%", -1}, {16, 6, "523 Hz", 64},
            {17, 1, "25%", 32}, {17, 5, "off", 0}, {18, 0, "-12 st", 32}, {18, 1, "25%", 64}, {18, 4, "4 hits", 3}, {18, 4, "loop", 127},
            {19, 3, "1/2", 31}, {19, 3, "≈1/2 +3%", 32}, {19, 4, "10 bits", 64}, {19, 6, "16 bits", 0},
            {13, 2, "8 Hz", 64}, {13, 2, "8hz", 64}, {13, 2, " 8 HZ ", 64}, {13, 2, "125 ms", 64}, {13, 2, "0.5 s", 32}, {13, 2, "5 Hz", 50.6}, {13, 2, "31.5 Hz", 127}, {13, 2, "32 Hz", 127}, {13, 2, "33 Hz", -1},
            {13, 2, "0.002 kHz", 32}, {13, 2, "stopped", 0}, {13, 2, "Stopped", 0}, {13, 2, "8", 8}, {13, 2, "8 (", 8}, {13, 2, "8 x", -1}, {13, 2, "8 dB", -1}, {13, 2, "-8 Hz", -1}, {13, 2, "0 s", -1}, {13, 2, "nan Hz", -1}, {13, 2, "inf Hz", -1},
            {10, 2, "8 Hz", -1}, {10, 2, "0.5 Hz", 64}, {10, 2, "2 s", 64},
            {13, 0, "11 kHz", 64}, {13, 0, "4.5k", 31.9}, {13, 0, "4500 Hz", 31.9}, {13, 0, "0", 64}, {13, 0, "-64", 0}, {13, 0, "+10", 74}, {13, 0, "25 kHz", -1},
            {13, 4, "50%", 96}, {13, 4, "-50 %", 32}, {13, 4, M "50.0%", 32}, {13, 4, "50", 114}, {13, 4, "120%", -1}, {10, 4, "-50%", 63}, {10, 4, "50%", -1}, {14, 4, "0%", 64},
            {13, 5, "90" DEG, 64}, {13, 5, "90 deg", 64}, {13, 5, "90", 90}, {10, 5, "45 deg", 64}, {13, 5, "200 deg", -1},
            {11, 2, "-20 dB", 97.9}, {11, 2, "-20db", 97.9}, {11, 2, M "39.1 dB", 64}, {11, 2, "-20", 0}, {11, 2, "0 dB", -1}, {11, 2, "-100 dB", -1},
            {11, 4, "2:1", 64.3}, {11, 4, "4:1", 96.4}, {11, 4, "85:1", 127}, {11, 4, "100:1", -1}, {11, 4, "0.5:1", -1}, {11, 4, "2:2", -1}, {11, 4, "2", 2},
            {11, 0, "3.5 ms", 64}, {11, 0, "13 ms", 95}, {11, 0, "0.01 s", 89}, {11, 0, "60 ms", -1}, {11, 1, "19 ms", 63}, {11, 1, "19 ms rise", 63}, {11, 5, "24.6 dB", 32}, {11, 5, "+24.6 dB", 32}, {11, 5, "49 dB", 127}, {11, 5, "60 dB", -1},
            {9, 0, "1.29 s", 64}, {9, 0, "1290 ms", 64}, {9, 0, "0.4 s", 0}, {9, 0, "10 s", -1}, {9, 2, "off", 127}, {9, 2, "372 ms", 64}, {9, 2, "3 s", -1}, {9, 5, "open", 127}, {9, 5, "695 Hz", 64}, {9, 5, "1k", 70}, {9, 5, "30 kHz", -1}, {9, 4, "open", -1}, {9, 5, "1 ms", -1}, {9, 4, "1 s", -1}, {13, 0, "1 ms", -1},
            {9, 7, "0 dB", 64}, {9, 7, "6 dB", 90.4}, {9, 7, M "\xe2\x88\x9e dB", 0}, {9, 7, "-inf dB", -1}, {9, 7, "12 dB", 127}, {9, 7, "20 dB", -1}, {9, 6, "0 dB", 0}, {9, 3, "64", 64},
            {14, 0, "11.6 ms", 64}, {14, 1, "5.8 ms", 64}, {14, 1, PM "5.8 ms", 64}, {14, 1, "12 ms", -1}, {14, 1, "", -1}, {14, 1, "slow", -1}, {14, 0, "00000000000000000000000000000000000000000000000000000001 ms", -1},
         };
         for (unsigned i = 0; i < sizeof typed / sizeof typed[0]; ++i) {
            const clap_plugin_t *e = create(typed[i].machine);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            double v = -1;
            const bool ok = pe->text_to_value(e, typed[i].id, typed[i].typed, &v);
            CHECK(ok ? fabs(v - typed[i].v) < 1e-9 && !signbit(v) : typed[i].v == -1, "machine %d knob %d typed '%s': %g, not %g", typed[i].machine, typed[i].id, typed[i].typed, ok ? v : -1, typed[i].v);
            e->destroy(e);
         }
         /* DEP's text is of DEL: it follows, and the host hears of it, no more than a few times a second */
         for (int m = 10; m <= 14; m += 4) {
            const clap_plugin_t *e = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, (uint32_t)m)->id);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            double v;
            CHECK(e->init(e) && e->activate(e, 48000, 1, 64) && e->start_processing(e), "start");
            at_tempo(e, 120, 4, 4);
            CHECK(at_tempo(e, 120, 4, 4) == 0, "settled");
            set_params(e, (Set[]){{0, 127}}, 1);
            CHECK(pe->value_to_text(e, 1, 64, t, sizeof t) && !strcmp(t, m == 10 ? "64.0 (" PM "11.2 ms)" : "64.0 (" PM "11.5 ms)"), "DEP with DEL 127: %s", t);
            CHECK(pe->text_to_value(e, 1, "5 ms", &v) && fabs(v - (m == 10 ? 28.7 : 27.8)) < 0.11, "DEP typed with DEL 127: %g", v);
            CHECK(at_tempo(e, 120, 4, 4) == 1, "DEL moved");
            int asked = 0;
            for (int i = 0; i < 750; ++i) {   /* a second of automation */
               set_params(e, (Set[]){{0, i % 127}}, 1);
               asked += at_tempo(e, 120, 4, 4);
            }
            CHECK(asked >= 4 && asked <= 6, "asked %d times in a second", asked);
            for (int i = 0; i < 200; ++i) at_tempo(e, 120, 4, 4);   /* the last one is not lost, */
            set_params(e, (Set[]){{0, 50}}, 1);
            CHECK(at_tempo(e, 120, 4, 4) == 1, "DEL moved later");
            set_params(e, (Set[]){{0, 49}}, 1);
            asked = 0;
            for (int i = 0; i < 200; ++i) asked += at_tempo(e, 120, 4, 4);
            CHECK(asked == 1, "the move after it: %d", asked);
            set_params(e, (Set[]){{0, 49}, {1, 3}, {2, 9}, {7, 20}, {AMP, 2}, {FILT + 2, 2}}, 6);   /* and nothing else is one */
            asked = 0;
            for (int i = 0; i < 200; ++i) asked += at_tempo(e, 120, 4, 4);
            CHECK(!asked, "asked %d times for nothing", asked);
            e->stop_processing(e);
            e->deactivate(e);
            e->destroy(e);
         }
         {
            const clap_plugin_t *e = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, 13)->id);   /* PHASER: DEP's sweep is around CNTR */
            CHECK(e->init(e) && e->activate(e, 48000, 1, 64) && e->start_processing(e), "start");
            at_tempo(e, 120, 4, 4);
            set_params(e, (Set[]){{0, 3}}, 1);
            int asked = 0;
            for (int i = 0; i < 200; ++i) asked += at_tempo(e, 120, 4, 4);
            CHECK(asked == 1, "PHASER's CNTR moved DEP's text: asked %d times", asked);
            set_params(e, (Set[]){{2, 9}, {3, 20}}, 2);   /* SPD and MIX are no one's */
            asked = 0;
            for (int i = 0; i < 200; ++i) asked += at_tempo(e, 120, 4, 4);
            CHECK(!asked, "asked %d times for nothing", asked);
            e->stop_processing(e);
            e->deactivate(e);
            e->destroy(e);
         }
         /* the setting: read by a new instance, and the others' hosts hear of it, each once */
         for (int pass = 0; pass < 2; ++pass) {
            const clap_plugin_t *e = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, 13)->id);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            const clap_plugin_t *g = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, 14)->id);
            CHECK(e->init(e) && g->init(g), "init");
            CHECK(!system(folder), "folder");
            FILE *f = fopen(settings, "w");
            CHECK(f && fputs(pass ? "hide_precise 0\n" : "editor_width 1368\nhide_precise 1\n", f) >= 0 && !fclose(f), "settings");
            const clap_plugin_t *q = NULL;
            CHECK(pe->value_to_text(e, 2, 64, t, sizeof t) && !strcmp(t, pass ? "64.0" : "64.0 (8.00 Hz)"), "before: %s", t);
            callbacks = text_rescans = value_rescans = 0;
            q = create(4);
            CHECK(text_rescans == 2 && !value_rescans, "%d text rescans, %d of values", text_rescans, value_rescans);
            const clap_plugin_params_t *pq = q->get_extension(q, CLAP_EXT_PARAMS);
            CHECK(pe->value_to_text(e, 2, 64, t, sizeof t) && !strcmp(t, pass ? "64.0 (8.00 Hz)" : "64.0"), "SPD: %s", t);
            CHECK(pe->value_to_text(e, 4, 64, t, sizeof t) && !strcmp(t, pass ? "0.0 (0.0%)" : "0.0"), "FB: %s", t);
            CHECK(pe->value_to_text(e, 7, 64.96, t, sizeof t) && !strcmp(t, pass ? "+1.0 (+0.3 dB)" : "+1.0"), "INP: %s", t);
            CHECK(pe->value_to_text(e, LFO + 5, 64, t, sizeof t) && !strcmp(t, pass ? "64 (2 bars)" : "64"), "LFO SPD: %s", t);
            CHECK(pe->value_to_text(e, DTIM, 63, t, sizeof t) && !strcmp(t, pass ? "63.0 (1/4)" : "63.0"), "DTIM: %s", t);
            CHECK(pq->value_to_text(q, SYN + 1, 104, t, sizeof t) && !strcmp(t, "+7.02 st (3/2)"), "the unit's own: %s", t);
            double v = -1;
            CHECK(pe->text_to_value(e, 2, "8 Hz", &v) && v == 64 && pe->text_to_value(e, DTIM, "1/4", &v) && v == 63 && pe->text_to_value(e, LFO + 5, "2 bars", &v) && v == 64, "typed: %g", v);
            q->destroy(q);
            callbacks = text_rescans = 0;
            q = create(4);   /* nothing new */
            CHECK(!text_rescans, "a rescan for nothing");
            g->destroy(g);   /* gone: it is not told */
            f = fopen(settings, "w");
            CHECK(f && fputs(pass ? "hide_precise 1\n" : "hide_precise 0\n", f) >= 0 && !fclose(f), "settings");
            q->destroy(q);
            q = create(4);
            CHECK(text_rescans == 1, "%d rescans", text_rescans);
            f = fopen(settings, "w");
            CHECK(f && fputs(pass ? "hide_precise 0\n" : "hide_precise 1\n", f) >= 0 && !fclose(f), "settings");
            q->destroy(q);
            e->destroy(e);
            q = create(4);
            CHECK(text_rescans == 1, "with no other instance: %d", text_rescans);
            q->destroy(q);
         }
         CHECK(!unlink(settings), "unlink");
         const clap_plugin_t *shown = create(0);
         shown->destroy(shown);
      }
      /* A second line that changes with another dial. A typed pulse width keeps its side of the fold. */
      for (int m = 15; m <= 19; m += 4) {
         const clap_plugin_t *e = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, (uint32_t)m)->id);
         const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
         CHECK(e->init(e) && e->activate(e, 48000, 1, 64) && e->start_processing(e), "start");
         at_tempo(e, 120, 4, 4);
         set_params(e, (Set[]){{m == 15 ? 4 : 1, m == 15 ? 19 : 0}}, 1);
         CHECK(at_tempo(e, 120, 4, 4) == 1, "machine %d: missing text rescan", m);
         CHECK(pe->value_to_text(e, 5, 64, t, sizeof t) && !strcmp(t, m == 15 ? "64.0 (31.2 ms)" : "64.0 (0 ct)"), "dependent value: %s", t);
         if (m == 15) CHECK(pe->value_to_text(e, 6, 64, t, sizeof t) && !strcmp(t, "64.0 (" M "5.2 dB)"), "F volume: %s", t);
         e->stop_processing(e);
         e->deactivate(e);
         e->destroy(e);
      }
      {
         const clap_plugin_t *e = create(16);
         const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
         double v = -1;
         set_params(e, (Set[]){{0, 100}}, 1);
         CHECK(pe->text_to_value(e, 0, "25%", &v) && v == 96 && pe->text_to_value(e, 0, "50%", &v) && v == 0, "SID duty: %g", v);
         e->destroy(e);
      }
      /* AMP, FILT and LEVEL in real units, the same on every machine: 0, 32, 64, 96 and 127 */
      {
#define X "\xc3\x97"
         static const struct { int id; const char *off[5], *on[5]; } unit[] = {   /* without and with the key tracking */
            {AMP, {"0.73 ms", "10.5 ms", "152 ms", "2.21 s", "30.1 s"}, {0}},
            {AMP + 1, {"none", "1/4", "1/2", "3/4", "≈0.99 bars"}, {0}},
            {AMP + 2, {"23.2 ms", "200 ms", "1.71 s", "14.2 s", "holds"}, {0}},
            {AMP + 3, {"23.2 ms", "200 ms", "1.71 s", "14.2 s", "holds"}, {0}},
            {AMP + 4, {M "86.1 dB", M "42.9 dB", "0.0 dB", "+24.2 dB", "+35.5 dB"}, {0}},
            {AMP + 5, {M "\xe2\x88\x9e dB", M "24.1 dB", M "12.0 dB", M "5.0 dB", M "0.1 dB"}, {0}},
            {AMP + 6, {"left", "L 7.6 dB", "R 0.1 dB", "R 7.9 dB", "right"}, {0}},
            {AMP + 7, {"off", "17.3 ms", "≈1/8T " M "2%", "≈3/4 +4%", "≈6.76 bars"}, {0}},
            {FILT, {"3.64 Hz", "29.1 Hz", "466 Hz", "7.46 kHz", "21.0 kHz"}, {M "2.00 oct", "+2.00 oct", "+6.00 oct", "+10.0 oct", "+13.0 oct"}},
            {FILT + 1, {"3.64 Hz", "29.1 Hz", "466 Hz", "7.46 kHz", "open"}, {M "2.00 oct", "+2.00 oct", "+6.00 oct", "+10.0 oct", "open"}},   /* BASE 0 */
            {FILT + 4, {"0.73 ms", "10.5 ms", "152 ms", "2.21 s", "30.1 s"}, {0}},
            {FILT + 5, {"23.2 ms", "142 ms", "862 ms", "5.26 s", "holds"}, {0}},
            {FILT + 6, {M "14.0 oct", M "3.50 oct", "0 oct", "+3.50 oct", "+13.6 oct"}, {0}},
            {FILT + 7, {M "14.0 oct", M "3.50 oct", "0 oct", "+3.50 oct", "+13.6 oct"}, {0}},
            {LEVEL, {M "\xe2\x88\x9e dB", M "24.1 dB", M "12.0 dB", M "5.0 dB", M "0.1 dB"}, {0}},
         };
         static const double at[5] = {0, 32, 64, 96, 127};
         double v;
         for (int m = 0; m < MACHINES; ++m) {
            const clap_plugin_t *e = create(m);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            for (int key = 0; key < 2; ++key) {
               set_params(e, (Set[]){{LPKEY, key}, {HPKEY, key}}, 2);
               for (unsigned i = 0; i < sizeof unit / sizeof unit[0]; ++i)
                  for (int k = 0; k < 5; ++k) {
                     const char *text = key && unit[i].on[0] ? unit[i].on[k] : unit[i].off[k];
                     char want[64], back[CLAP_NAME_SIZE];
                     const bool sign = unit[i].id == AMP + 4 || unit[i].id == AMP + 6 || unit[i].id >= FILT + 6;
                     const double n = at[k] - (sign && unit[i].id < LEVEL ? 64 : 0);
                     snprintf(want, sizeof want, sign && unit[i].id < LEVEL && n ? "%+.1f (%s)" : "%.1f (%s)", n, text);
                     CHECK(pe->value_to_text(e, unit[i].id, at[k], t, sizeof t) && !strcmp(t, want), "machine %d knob %d at %g, key %d: '%s', not '%s'", m, unit[i].id, at[k], key, t, want);
                     if (strstr(text, "≈")) continue;   /* not typed back: it is not exact */
                     CHECK(pe->text_to_value(e, unit[i].id, text, &v) && pe->value_to_text(e, unit[i].id, v, back, sizeof back) && strstr(back, text), "machine %d knob %d typed '%s': %g, '%s'", m, unit[i].id, text, v, back);
                  }
            }
            /* each filter by its own switch; WDTH counts from BASE */
            set_params(e, (Set[]){{LPKEY, 0}, {HPKEY, 1}, {FILT, 32}}, 3);
            CHECK(pe->value_to_text(e, FILT, 32, t, sizeof t) && !strcmp(t, "32.0 (+2.00 oct)") && pe->value_to_text(e, FILT + 1, 32, t, sizeof t) && !strcmp(t, "32.0 (466 Hz)"), "HPF alone: %s", t);
            set_params(e, (Set[]){{LPKEY, 1}, {HPKEY, 0}}, 2);
            CHECK(pe->value_to_text(e, FILT, 32, t, sizeof t) && !strcmp(t, "32.0 (29.1 Hz)") && pe->value_to_text(e, FILT + 1, 32, t, sizeof t) && !strcmp(t, "32.0 (+6.00 oct)"), "LPF alone: %s", t);
            e->destroy(e);
         }
         const clap_plugin_t *e = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, 5)->id);
         const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
         CHECK(e->init(e) && e->activate(e, 48000, 1, 64) && e->start_processing(e), "start");
         static const struct { int id, base, key; double v; const char *text; } between[] = {   /* how each rounds, and the ends of the filter */
            {AMP, 0, 0, 63.9, "63.9 (140 ms)"}, {AMP, 0, 0, 63.96, "63.9 (140 ms)"}, {AMP, 0, 0, 64, "64.0 (152 ms)"}, {AMP, 0, 0, 64.9, "64.9 (152 ms)"}, {FILT + 4, 0, 0, 63.96, "63.9 (140 ms)"},
            {AMP + 2, 0, 0, 63, "63.0 (1.60 s)"}, {AMP + 2, 0, 0, 63.04, "63.1 (1.71 s)"}, {AMP + 2, 0, 0, 63.1, "63.1 (1.71 s)"}, {AMP + 2, 0, 0, 64, "64.0 (1.71 s)"}, {AMP + 3, 0, 0, 126.2, "126.2 (holds)"}, {AMP + 2, 0, 0, 126, "126.0 (91.1 s)"},
            {FILT + 5, 0, 0, 63.04, "63.1 (862 ms)"}, {FILT + 5, 0, 0, 63, "63.0 (816 ms)"}, {AMP + 7, 0, 0, 64.96, "64.9 (≈1/8T " M "2%)"}, {AMP + 7, 0, 0, 0.9, "0.9 (off)"}, {AMP + 7, 0, 0, 1, "1.0 (1.9 ms)"},
            {AMP + 1, 0, 0, 0.9, "0.9 (none)"}, {AMP + 1, 0, 0, 1, "1.0 (15.6 ms)"}, {AMP + 1, 0, 0, 1.9, "1.9 (29.7 ms)"}, {AMP + 1, 0, 0, 2, "2.0 (1/64)"}, {AMP + 1, 0, 0, 48, "48.0 (3/8)"},
            {FILT, 0, 0, 8, "8.0 (3.64 Hz)"}, {FILT, 0, 0, 9, "9.0 (3.97 Hz)"}, {FILT, 0, 0, 108, "108.0 (21.0 kHz)"}, {FILT, 0, 0, 48, "48.0 (117 Hz)"}, {FILT, 0, 1, 16, "16.0 (0 oct)"}, {FILT, 0, 1, 24, "24.0 (+1.00 oct)"}, {FILT, 0, 1, 12, "12.0 (" M "0.50 oct)"}, {FILT, 0, 1, 16.1, "16.1 (+0.02 oct)"},
            {FILT + 1, 0, 0, 107, "107.0 (19.3 kHz)"}, {FILT + 1, 0, 0, 108, "108.0 (open)"}, {FILT + 1, 60, 0, 47, "47.0 (19.3 kHz)"}, {FILT + 1, 60, 0, 48, "48.0 (open)"}, {FILT + 1, 0, 1, 106, "106.0 (+11.2 oct)"}, {FILT + 1, 0, 1, 107, "107.0 (open)"}, {FILT + 1, 127, 1, 0, "0.0 (open)"},
            {AMP + 4, 0, 0, 63.9, "-0.1 (0.0 dB)"}, {AMP + 4, 0, 0, 63.7, "-0.3 (" M "0.3 dB)"}, {AMP + 4, 0, 0, 65, "+1.0 (+0.1 dB)"}, {AMP + 5, 0, 0, 100, "100.0 (" M "4.3 dB)"}, {FILT + 6, 0, 0, 65, "+1.0 (0 oct)"}, {FILT + 6, 0, 0, 66, "+2.0 (+0.01 oct)"}, {LEVEL, 0, 0, 100, "100.0 (" M "4.3 dB)"},
         };
         for (unsigned i = 0; i < sizeof between / sizeof between[0]; ++i) {
            set_params(e, (Set[]){{FILT, between[i].base}, {LPKEY, between[i].key}, {HPKEY, between[i].key}}, 3);
            CHECK(pe->value_to_text(e, between[i].id, between[i].v, t, sizeof t) && !strcmp(t, between[i].text), "knob %d at %g, BASE %d, key %d: '%s', not '%s'", between[i].id, between[i].v, between[i].base, between[i].key, t, between[i].text);
         }
         static const struct { int id, base, key; const char *typed; double v; } typed[] = {   /* -1: refused */
            {AMP, 0, 0, "150 ms", 64}, {AMP, 0, 0, "2 s", 95}, {AMP, 0, 0, "0.73 ms", 0}, {AMP, 0, 0, "40 s", -1}, {AMP, 0, 0, "1/4", -1}, {AMP, 0, 0, "64", 64}, {AMP, 0, 0, "64 (x", 64}, {AMP, 0, 0, "64 x", -1},
            {AMP + 2, 0, 0, "1.71 s", 64}, {AMP + 2, 0, 0, "200 ms", 32}, {AMP + 2, 0, 0, "holds", 127}, {AMP + 3, 0, 0, "Holds", 127}, {AMP + 2, 0, 0, "120 s", -1}, {AMP + 2, 0, 0, "off", -1},
            {AMP + 1, 0, 0, "1/4", 32}, {AMP + 1, 0, 0, "1/8T", 10.7}, {AMP + 1, 0, 0, "3/8", 48}, {AMP + 1, 0, 0, "500 ms", 32}, {AMP + 1, 0, 0, "none", 0}, {AMP + 1, 0, 0, "1 bar", 127}, {AMP + 1, 0, 0, "2 bars", -1}, {AMP + 1, 0, 0, "1/256", -1}, {AMP + 1, 0, 0, "off", -1}, {AMP + 1, 0, 0, "32", 32},
            {AMP + 7, 0, 0, "off", 0}, {AMP + 7, 0, 0, "1/4", 80}, {AMP + 7, 0, 0, "1 bar", 99}, {AMP + 7, 0, 0, "100 ms", 57}, {AMP + 7, 0, 0, "10 bars", -1}, {AMP + 7, 0, 0, "none", -1}, {AMP + 7, 0, 0, "1 ms", -1},
            {AMP + 4, 0, 0, "-12 dB", 54.8}, {AMP + 4, 0, 0, "+24 dB", 95.7}, {AMP + 4, 0, 0, "0 dB", 64}, {AMP + 4, 0, 0, "40 dB", -1}, {AMP + 4, 0, 0, "12", 76}, {AMP + 5, 0, 0, "-6 dB", 90.6}, {AMP + 5, 0, 0, "-12 dB", 64}, {AMP + 5, 0, 0, "3 dB", -1}, {LEVEL, 0, 0, "-6 dB", 90.6}, {LEVEL, 0, 0, "100", 100},
            {FILT, 0, 0, "466 Hz", 64}, {FILT, 0, 0, "1 kHz", 72.8}, {FILT, 0, 0, "1k", 72.8}, {FILT, 0, 0, "30 kHz", -1}, {FILT, 0, 0, "x2", -1}, {FILT, 0, 1, "x2", 24}, {FILT, 0, 1, "2x", 24}, {FILT, 0, 1, X "2", 24}, {FILT, 0, 1, "2" X, 24}, {FILT, 0, 1, "X0.5", 8}, {FILT, 0, 1, "12 st", 24}, {FILT, 0, 1, "-24 st", 0},
            {FILT, 0, 1, "1 oct", 24}, {FILT, 0, 1, "0.1x", -1}, {FILT, 0, 1, "0.2x", -1}, {FILT, 0, 1, M "x2", -1}, {FILT, 0, 1, "x-2", -1}, {FILT, 0, 1, "466 Hz", -1}, {FILT, 0, 1, "x", -1}, {FILT, 0, 1, "x2x", -1}, {FILT, 0, 1, "2", 2}, {FILT, 0, 1, "64", 64}, {FILT, 0, 1, "+2 oct", 32}, {FILT, 0, 1, M "2.00 oct", 0}, {FILT, 0, 1, "0 oct", 16}, {FILT, 0, 1, "-3 oct", -1}, {FILT, 0, 1, "14 oct", -1}, {FILT, 0, 1, "2 oct x", -1}, {FILT, 0, 1, "x2 oct", -1}, {FILT + 6, 0, 0, "x2", -1}, {FILT + 6, 0, 1, "x2", -1},
            {FILT + 1, 0, 0, "1 kHz", 72.8}, {FILT + 1, 32, 0, "1 kHz", 40.8}, {FILT + 1, 32, 0, "20 Hz", -1}, {FILT + 1, 0, 0, "open", 127}, {FILT + 1, 32, 1, "x16", 16}, {FILT + 1, 32, 1, "x2", -1}, {FILT + 1, 32, 1, "open", 127}, {FILT + 1, 32, 1, "+4 oct", 16}, {FILT + 1, 0, 1, "+11.2 oct", 106},
            {FILT + 5, 0, 0, "862 ms", 64}, {FILT + 5, 0, 0, "holds", 127}, {FILT + 4, 0, 0, "152 ms", 64}, {FILT + 6, 0, 0, "-3.5 oct", 32}, {FILT + 6, 0, 0, "+3.5 oct", 96}, {FILT + 7, 0, 0, "12 st", 81.1}, {FILT + 7, 0, 0, "15 oct", -1}, {FILT + 7, 0, 0, "3.5", 67.5},
            {AMP + 6, 0, 0, "0 dB", 64}, {FILT + 2, 0, 0, "5 x", 5},   /* PAN and HPQ: as ever */
         };
         for (unsigned i = 0; i < sizeof typed / sizeof typed[0]; ++i) {
            set_params(e, (Set[]){{FILT, typed[i].base}, {LPKEY, typed[i].key}, {HPKEY, typed[i].key}}, 3);
            v = -1;
            const bool ok = pe->text_to_value(e, typed[i].id, typed[i].typed, &v);
            CHECK(ok ? fabs(v - typed[i].v) < 1e-9 && !signbit(v) : typed[i].v == -1, "knob %d typed '%s', BASE %d, key %d: %g, not %g", typed[i].id, typed[i].typed, typed[i].base, typed[i].key, ok ? v : -1, typed[i].v);
         }
         /* the host hears of BASE's and WDTH's texts when a switch changes, and of WDTH's as BASE moves */
         set_params(e, (Set[]){{FILT, 0}, {LPKEY, 1}, {HPKEY, 1}}, 3);
         for (int i = 0; i < 400; ++i) at_tempo(e, 120, 4, 4);
         for (int k = 0; k < 4; ++k) {
            callbacks = text_rescans = 0;
            set_params(e, (Set[]){{k & 1 ? HPKEY : LPKEY, k < 2 ? 0 : 1}}, 1);
            CHECK(callbacks == 1, "a key switch changed a text: %d", callbacks);
            e->on_main_thread(e);
            CHECK(text_rescans == 1, "a rescan of the texts");
         }
         callbacks = 0;
         set_params(e, (Set[]){{LPKEY, 1}, {HPKEY, 1}, {FILT, 0}, {FILT + 1, 5}, {FILT + 5, 5}, {AMP, 5}, {AMP + 1, 5}, {LEVEL, 5}, {BEND, 4}}, 9);
         CHECK(!callbacks && at_tempo(e, 120, 4, 4) == 0, "no other's text");
         set_params(e, (Set[]){{FILT, 9}}, 1);
         CHECK(!callbacks && at_tempo(e, 120, 4, 4) == 1, "BASE moved WDTH");
         int asked = 0;
         for (int i = 0; i < 750; ++i) { set_params(e, (Set[]){{FILT, i % 100}}, 1); asked += at_tempo(e, 120, 4, 4); }
         CHECK(asked >= 4 && asked <= 6, "asked %d times in a second", asked);
         for (int i = 0; i < 400; ++i) at_tempo(e, 120, 4, 4);
         /* HOLD and PORT in the host's bar, and under 30 ms in ms: the host hears of the tempo only then */
         set_params(e, (Set[]){{AMP + 1, 64}, {AMP + 7, 64}}, 2);
         at_tempo(e, 120, 4, 4);
         CHECK(at_tempo(e, 140, 4, 4) == 0, "neither reads in ms");
         CHECK(at_tempo(e, 140, 2, 4) == 1 && pe->value_to_text(e, AMP + 1, 64, t, sizeof t) && !strcmp(t, "64.0 (1 bar)"), "HOLD in 2/4: %s", t);
         CHECK(at_tempo(e, 140, 4, 4) == 1, "and back");
         for (int k = 0; k < 2; ++k) {
            const int id = k ? AMP + 7 : AMP + 1;
            set_params(e, (Set[]){{AMP + 1, 64}, {AMP + 7, 64}}, 2);
            set_params(e, (Set[]){{id, k ? 32 : 2}}, 1);
            CHECK(at_tempo(e, 60, 4, 4) == 1, "knob %d was in ms at 140", id);
            CHECK(at_tempo(e, 200, 4, 4) == 1, "knob %d reads in ms", id);
            CHECK(pe->value_to_text(e, (clap_id)id, k ? 32 : 2, t, sizeof t) && strstr(t, " ms)"), "knob %d at 200: %s", id, t);
            CHECK(at_tempo(e, 210, 4, 4) == 1 && at_tempo(e, 210, 4, 4) == 0 && at_tempo(e, 60, 4, 4) == 1 && at_tempo(e, 50, 4, 4) == 0, "knob %d leaves ms", id);
            at_tempo(e, 140, 4, 4);
         }
         set_params(e, (Set[]){{AMP + 1, 0}, {AMP + 7, 0}}, 2);
         CHECK(at_tempo(e, 290, 4, 4) == 0 && at_tempo(e, 120, 4, 4) == 0, "no HOLD and no PORT have no tempo");
         /* Hide Precise Values hides these too */
         CHECK(!system(folder), "folder");
         FILE *f = fopen(settings, "w");
         CHECK(f && fputs("hide_precise 1\n", f) >= 0 && !fclose(f), "settings");
         const clap_plugin_t *q = create(0);
         q->destroy(q);
         for (unsigned i = 0; i < sizeof unit / sizeof unit[0]; ++i)
            CHECK(pe->value_to_text(e, unit[i].id, 64, t, sizeof t) && !strchr(t, '('), "hidden knob %d: %s", unit[i].id, t);
         CHECK(pe->text_to_value(e, AMP, "152 ms", &v) && v == 64, "typed while hidden: %g", v);
         CHECK(!unlink(settings), "unlink");
         q = create(0);
         q->destroy(q);
         e->stop_processing(e); e->deactivate(e); e->destroy(e);
      }
      /* EFX on every machine, the synth machines' SYN, DPTH and ADD on PTCH: 0, 32, 64, 96 and 127 */
      {
         static const struct { int machine, id, signed_; const char *text[5]; } unit[] = {   /* machine -1: all */
            {-1, EFX, 0, {"31.6 Hz", "160 Hz", "810 Hz", "4.11 kHz", "19.8 kHz"}},
            {-1, EFX + 1, 1, {M "29.6 dB", M "14.6 dB", "+0.9 dB", "+20.8 dB", "+36.0 dB"}},
            {-1, EFX + 2, 0, {"off", "9.37 kHz", "5.21 kHz", "3.67 kHz", "2.81 kHz"}},
            {-1, EFX + 4, 1, {"0.0 dB", M "12.0 dB", "off", M "12.0 dB", M "0.3 dB"}},
            {-1, EFX + 5, 0, {"0.0%", "50.0%", "100%", "150%", "198%"}},
            {-1, EFX + 6, 0, {"15.5 Hz", "104 Hz", "693 Hz", "4.25 kHz", "9.76 kHz"}},
            {-1, EFX + 7, 0, {"15.5 Hz", "104 Hz", "695 Hz", "4.70 kHz", "open"}},
            {0, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
            {2, 0, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", M "6.0 dB", M "2.5 dB", M "0.1 dB"}},
            {2, 1, 0, {"0 ct", M "13/+14 ct", M "27/+27 ct", M "40/+41 ct", M "53/+55 ct"}},
            {2, 5, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", M "6.0 dB", M "2.5 dB", M "0.1 dB"}},
            {2, 6, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", M "6.0 dB", M "2.5 dB", M "0.1 dB"}},
            {2, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
            {3, 0, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", M "6.0 dB", M "2.5 dB", M "0.1 dB"}},
            {3, 1, 0, {"0 ct", PM "6.8 ct", PM "14 ct", PM "20 ct", PM "27 ct"}},
            {3, 2, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", M "6.0 dB", M "2.5 dB", M "0.1 dB"}},
            {3, 3, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", M "6.0 dB", M "2.5 dB", M "0.1 dB"}},
            {3, 4, 1, {"1.0%", "25.5%", "50.0%", "74.5%", "98.2%"}},
            {3, 5, 0, {"stopped", "0.67 Hz", "1.35 Hz", "2.02 Hz", "2.67 Hz"}},
            {3, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
            {4, 4, 1, {"1.0%", "25.5%", "50.0%", "74.5%", "98.2%"}},
            {4, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
            {5, 1, 1, {X "0.750", X "0.875", X "1.000", X "1.125", X "1.246"}},
            {5, 2, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "639 ms", "41.4 ms"}},
            {5, 5, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "+14.0 dB", "+19.0 dB"}},
            {5, 6, 0, {"20.0 Hz", "134 Hz", "894 Hz", "5.98 kHz", "37.7 kHz"}},
            {5, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
            {6, 1, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "639 ms", "41.4 ms"}},
            {6, 3, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "639 ms", "41.4 ms"}},
            {6, 5, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "639 ms", "41.4 ms"}},
            {6, 6, 0, {"20.0 Hz", "134 Hz", "894 Hz", "5.98 kHz", "37.7 kHz"}},
            {6, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
            {7, 2, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "+14.0 dB", "+19.0 dB"}},
            {7, 5, 0, {M "\xe2\x88\x9e dB", M "12.0 dB", "0.0 dB", "639 ms", "41.4 ms"}},
            {7, 7, 1, {M "200 ct", M "100 ct", "0 ct", "+100 ct", "+197 ct"}},
         };
         static const double at[5] = {0, 32, 64, 96, 127};
         double v;
         for (int m = 0; m < MACHINES; ++m) {
            const clap_plugin_t *e = create(m);
            const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
            for (unsigned i = 0; i < sizeof unit / sizeof unit[0]; ++i)
               for (int k = 0; k < 5 && (unit[i].machine < 0 || unit[i].machine == m); ++k) {
                  char want[64], back[CLAP_NAME_SIZE];
                  const int id = unit[i].id;
                  const double n = at[k] - (unit[i].signed_ ? 64 : 0);
                  snprintf(want, sizeof want, unit[i].signed_ && n ? "%+.1f (%s)" : "%.1f (%s)", n, unit[i].text[k]);
                  if (id == EFX + 4) set_params(e, (Set[]){{id, at[k]}}, 1);   /* what is typed keeps its side */
                  CHECK(pe->value_to_text(e, id, at[k], t, sizeof t) && !strcmp(t, want), "machine %d knob %d at %g: '%s', not '%s'", m, id, at[k], t, want);
                  CHECK(pe->text_to_value(e, id, unit[i].text[k], &v) && pe->value_to_text(e, id, v, back, sizeof back), "machine %d knob %d typed '%s'", m, id, unit[i].text[k]);
                  CHECK(strstr(back, unit[i].text[k]) || (strchr(unit[i].text[k], '/') && fabs(v - at[k]) < 1.5), "machine %d knob %d typed '%s': %g, '%s'", m, id, unit[i].text[k], v, back);   /* of UNIW's two it takes the one above */
               }
            e->destroy(e);
         }
         /* DPTH and ADD: only on PTCH, by the range in DEST; DPTH by the wave */
         const clap_plugin_t *e = factory->create_plugin(factory, &counter, factory->get_plugin_descriptor(factory, 3)->id);
         const clap_plugin_params_t *pe = e->get_extension(e, CLAP_EXT_PARAMS);
         CHECK(e->init(e) && e->activate(e, 48000, 1, 64) && e->start_processing(e), "start");
         static const char *const depth[8] = {PM "26 ct", PM "51 ct", PM "1.79 st", PM "3.07 st", PM "6.14 st", PM "12.3 st", PM "24.6 st", PM "49.1 st"};
         static const char *const wave[11] = {PM "3.07 st", PM "3.07 st", PM "3.07 st", PM "3.07 st", PM "3.07 st", PM "3.07 st", "+3.07 st", M "3.07 st", "+3.07 st", M "3.07 st", PM "1.53 st"};
         static const char *const add[8] = {"+1.01 st", "+2.01 st", "+7.05 st", "+12.1 st", "+24.2 st", "+48.3 st", "+96.7 st", "+130 st"};
         char want[64];
         for (int l = 0; l < 3; ++l) {
            const int lfo = LFO + 8 * l, dpth = lfo + 7;
            for (int range = 0; range < 8; ++range) {
               set_params(e, (Set[]){{lfo, 0}, {lfo + 1, range}, {lfo + 3, 0}}, 3);
               snprintf(want, sizeof want, "127 (%s)", depth[range]);
               CHECK(pe->value_to_text(e, (clap_id)dpth, 127, t, sizeof t) && !strcmp(t, want), "DPTH 127 on range %d: '%s', not '%s'", range, t, want);
               CHECK(pe->text_to_value(e, (clap_id)dpth, t, &v) && v == 127 && pe->text_to_value(e, (clap_id)dpth, depth[range], &v) && v > 124 && v == floor(v), "typed back: %g", v);
               CHECK(pe->value_to_text(e, (clap_id)dpth, 0, t, sizeof t) && !strcmp(t, "0 (0 ct)"), "DPTH 0: '%s'", t);
            }
            for (int w = 0; w < 11; ++w) {
               set_params(e, (Set[]){{lfo + 1, 3}, {lfo + 3, w}}, 2);
               snprintf(want, sizeof want, "127 (%s)", wave[w]);
               CHECK(pe->value_to_text(e, (clap_id)dpth, 127, t, sizeof t) && !strcmp(t, want), "DPTH 127 of wave %d: '%s', not '%s'", w, t, want);
               CHECK(pe->text_to_value(e, (clap_id)dpth, wave[w], &v) && v == 127, "wave %d, typed '%s': %g", w, wave[w], v);
               CHECK(pe->text_to_value(e, (clap_id)dpth, "1 st", &v) && v == (w == 10 ? 83 : 41), "wave %d, typed 1 st: %g", w, v);
            }
            for (int page = 1; page < 9; ++page) {
               set_params(e, (Set[]){{lfo, page}}, 1);
               CHECK(pe->value_to_text(e, (clap_id)dpth, 64, t, sizeof t) && !strcmp(t, "64"), "DPTH on page %d: '%s'", page, t);
               CHECK(pe->text_to_value(e, (clap_id)dpth, "64", &v) && v == 64 && !pe->text_to_value(e, (clap_id)dpth, "1 st", &v) && !pe->text_to_value(e, (clap_id)dpth, "1/4", &v), "DPTH typed on page %d", page);
            }
            set_params(e, (Set[]){{lfo, 0}, {lfo + 1, 4}, {lfo + 3, 0}}, 3);
         }
         for (int row = 0; row < 4; ++row) {
            const int page = ASSIGN + 3 * row, a = page + 2;
            for (int range = 0; range < 8; ++range) {
               set_params(e, (Set[]){{page, 0}, {page + 1, range}}, 2);
               snprintf(want, sizeof want, "+63 (%s)", add[range]);
               CHECK(pe->value_to_text(e, (clap_id)a, 127, t, sizeof t) && !strcmp(t, want), "ADD on range %d: '%s', not '%s'", range, t, want);
               CHECK(pe->text_to_value(e, (clap_id)a, t, &v) && v == 127 && pe->text_to_value(e, (clap_id)a, add[range], &v) && v > (range == 7 ? 105 : 126) && v == floor(v), "typed back on range %d: %g", range, v);
               CHECK(pe->value_to_text(e, (clap_id)a, 64, t, sizeof t) && !strcmp(t, "0 (0 ct)"), "ADD 0: '%s'", t);
               CHECK(pe->value_to_text(e, (clap_id)a, 0, t, sizeof t) && strstr(t, "-64 (" M), "ADD -64: '%s'", t);
            }
            set_params(e, (Set[]){{page + 1, 3}}, 1);
            CHECK(pe->text_to_value(e, (clap_id)a, "-12 st", &v) && v == 1 && pe->text_to_value(e, (clap_id)a, "1 oct", &v) && v == 127 && pe->text_to_value(e, (clap_id)a, "-20", &v) && v == 44, "ADD typed: %g", v);
            set_params(e, (Set[]){{page, 2}}, 1);
            CHECK(pe->value_to_text(e, (clap_id)a, 100, t, sizeof t) && !strcmp(t, "+36"), "ADD on AMP: '%s'", t);
            CHECK(pe->text_to_value(e, (clap_id)a, "+36", &v) && v == 100 && !pe->text_to_value(e, (clap_id)a, "1 st", &v), "ADD typed on AMP: %g", v);
         }
         static const struct { int machine, id; double by, v; const char *text; } between[] = {   /* how each rounds */
            {3, EFX + 1, 0, 63, "-1.0 (0.0 dB)"}, {3, EFX + 1, 0, 63.96, "-0.1 (0.0 dB)"}, {3, EFX + 1, 0, 64.96, "+0.9 (+0.9 dB)"}, {3, EFX + 2, 0, 1, "1.0 (40.0 kHz)"}, {3, EFX + 2, 0, 0.4, "0.4 (off)"}, {3, EFX + 2, 0, 0.6, "0.6 (40.0 kHz)"},
            {3, EFX + 2, 0, 63.46, "63.4 (5.34 kHz)"}, {3, EFX + 2, 0, 63.54, "63.5 (5.21 kHz)"}, {3, EFX + 4, 0, 63.9, "-0.1 (" M "112.2 dB)"}, {3, EFX + 4, 0, 65, "+1.0 (" M "72.2 dB)"}, {3, EFX + 4, 0, 1, "-63.0 (" M "0.3 dB)"},
            {3, EFX + 6, 0, 63.96, "63.9 (654 Hz)"}, {3, EFX + 7, 0, 63.96, "63.9 (655 Hz)"}, {3, EFX + 7, 0.5, 63.46, "63.4 (655 Hz)"}, {3, EFX + 7, 0.5, 63.5, "63.5 (695 Hz)"}, {3, EFX + 7, 32, 32, "32.0 (695 Hz)"}, {3, EFX + 7, 0, 116, "116.0 (21.6 kHz)"}, {3, EFX + 7, 0, 117, "117.0 (open)"}, {3, EFX + 7, 100, 60, "60.0 (open)"},
            {2, 1, 0, 1, "1.0 (" PM "0.4 ct)"}, {2, 1, 0, 23, "23.0 (" PM "9.7 ct)"}, {2, 1, 0, 24, "24.0 (" M "10/+10 ct)"}, {2, 1, 0, 0.4, "0.4 (0 ct)"}, {2, 1, 0, 63.46, "63.4 (" M "26/+27 ct)"}, {3, 1, 0, 0.1, "0.1 (0 ct)"}, {3, 5, 0, 1, "1.0 (47.6 s)"}, {3, 5, 0, 5, "5.0 (0.11 Hz)"}, {0, 7, 0, 63, "-1.0 (" M "3.1 ct)"}, {0, 7, 0, 70, "+6.0 (+19 ct)"},
            {5, 2, 0, 64.1, "64.1 (2280 s)"}, {5, 2, 0, 80, "80.0 (9.93 s)"}, {5, 2, 0, 63, "63.0 (" M "0.3 dB)"}, {5, 5, 0, 63, "63.0 (" M "0.3 dB)"}, {5, 6, 0, 63.96, "63.9 (843 Hz)"}, {5, 1, 0, 64.1, "+0.1 (" X "1.000)"}, {7, 2, 0, 86.1, "86.1 (+11.5 dB)"}, {7, 2, 0, 64.1, "64.1 (+0.1 dB)"}, {5, 5, 0, 64, "64.0 (0.0 dB)"},
         };
         for (unsigned i = 0; i < sizeof between / sizeof between[0]; ++i) {
            const clap_plugin_t *b = create(between[i].machine);
            const clap_plugin_params_t *pb = b->get_extension(b, CLAP_EXT_PARAMS);
            set_params(b, (Set[]){{EFX + 6, between[i].by}}, 1);
            CHECK(pb->value_to_text(b, (clap_id)between[i].id, between[i].v, t, sizeof t) && !strcmp(t, between[i].text), "machine %d knob %d at %g: '%s', not '%s'", between[i].machine, between[i].id, between[i].v, t, between[i].text);
            b->destroy(b);
         }
         static const struct { int machine, id, with; double by; const char *typed; double v; } typed[] = {   /* with: a parameter set to by; -1: refused */
            {3, EFX, 0, 0, "1 kHz", 68.2}, {3, EFX, 0, 0, "160 Hz", 32}, {3, EFX, 0, 0, "25 kHz", -1}, {3, EFX, 0, 0, "20 Hz", -1}, {3, EFX, 0, 0, "1/160 Hz", -1}, {11, 5, 0, 0, "10 ms", -1}, {3, EFX + 1, 0, 0, "0 dB", 63}, {3, EFX + 1, 0, 0, "+12 dB", 80}, {3, EFX + 1, 0, 0, "-14.6 dB", 32}, {3, EFX + 1, 0, 0, "40 dB", -1}, {3, EFX + 1, 0, 0, "6", 70},
            {3, EFX + 2, 0, 0, "10 kHz", 30}, {3, EFX + 2, 0, 0, "off", 0}, {3, EFX + 2, 0, 0, "44.1 kHz", -1}, {3, EFX + 2, 0, 0, "1 kHz", -1}, {3, EFX + 2, 0, 0, "open", -1},
            {3, EFX + 4, EFX + 4, 64, "-12 dB", 96}, {3, EFX + 4, EFX + 4, 100, "-12 dB", 96}, {3, EFX + 4, EFX + 4, 63.9, "-12 dB", 32}, {3, EFX + 4, EFX + 4, 0, "-12 dB", 32}, {3, EFX + 4, EFX + 4, 0, "0 dB", 0}, {3, EFX + 4, EFX + 4, 100, "0 dB", 127}, {3, EFX + 4, EFX + 4, 100, "0.0 dB", 127}, {3, EFX + 4, EFX + 4, 100, "off", 64}, {3, EFX + 4, EFX + 4, 10, "Off", 64}, {3, EFX + 4, EFX + 4, 100, "1 dB", -1}, {3, EFX + 4, EFX + 4, 100, "-32", 32},
            {3, EFX + 5, 0, 0, "100%", 64}, {3, EFX + 5, 0, 0, "50 %", 32}, {3, EFX + 5, 0, 0, "-50%", -1}, {3, EFX + 5, 0, 0, "198%", 127}, {3, EFX + 5, 0, 0, "250%", -1}, {3, EFX + 6, 0, 0, "693 Hz", 64}, {3, EFX + 6, 0, 0, "open", -1},
            {3, EFX + 7, EFX + 6, 0, "1 kHz", 70}, {3, EFX + 7, EFX + 6, 40, "1 kHz", 30}, {3, EFX + 7, EFX + 6, 40, "open", 127}, {3, EFX + 7, EFX + 6, 80, "1 kHz", -1},
            {0, 7, 0, 0, "1 st", 96}, {0, 7, 0, 0, "-1 st", 32}, {0, 7, 0, 0, "-50 ct", 48}, {0, 7, 0, 0, "50 cents", 80}, {0, 7, 0, 0, "3 st", -1}, {0, 7, 0, 0, "0 ct", 64}, {0, 7, 0, 0, "10", 74}, {0, 7, 0, 0, "10 c", -1}, {0, 7, 0, 0, "1/4", -1},
            {2, 1, 0, 0, "20 ct", 47}, {2, 1, 0, 0, PM "20 ct", 47}, {2, 1, 0, 0, M "40/+41 ct", 96}, {2, 1, 0, 0, "55 ct", 127}, {2, 1, 0, 0, "60 ct", -1}, {2, 1, 0, 0, "-20 ct", -1}, {3, 1, 0, 0, "10 cent", 47}, {3, 1, 0, 0, "0.1 st", 47}, {3, 1, 0, 0, "5.5 ct", 26},
            {2, 0, 0, 0, "-6 dB", 64}, {2, 0, 0, 0, "-5 dB", 72}, {2, 0, 0, 0, "0 dB", 127}, {2, 0, 0, 0, M "\xe2\x88\x9e dB", 0}, {2, 0, 0, 0, "2 dB", -1}, {3, 4, 0, 0, "25%", 31.3}, {3, 4, 0, 0, "50%", 64}, {3, 4, 0, 0, "101%", -1}, {3, 5, 0, 0, "1 Hz", 47.6}, {3, 5, 0, 0, "2 s", 24}, {3, 5, 0, 0, "stopped", 0}, {3, 5, 0, 0, "3 Hz", -1},
            {5, 1, 0, 0, "x1.1", 89.6}, {5, 1, 0, 0, "1.25x", 127}, {5, 1, 0, 0, X "0.875", 32}, {5, 1, 0, 0, "x2", -1}, {5, 1, 0, 0, "1 st", 79}, {5, 2, 0, 0, "-12 dB", 32}, {5, 2, 0, 0, "0 dB", 64}, {5, 2, 0, 0, "0.1 dB", -1}, {5, 2, 0, 0, "50 dB", -1}, {5, 2, 0, 0, "10 s", 80}, {5, 2, 0, 0, "639 ms", 96}, {5, 2, 0, 0, "41 ms", 127}, {5, 2, 0, 0, "5 ms", -1}, {5, 2, 0, 0, "-5 ms", -1}, {5, 2, 0, 0, "0 ms", -1}, {5, 2, 0, 0, "90", 90},
            {5, 5, 0, 0, "0 dB", 64}, {5, 5, 0, 0, "-12 dB", 32}, {5, 5, 0, 0, "10 s", -1}, {5, 5, 0, 0, "+14 dB", 96}, {5, 5, 0, 0, "19 dB", 127}, {5, 5, 0, 0, "20 dB", -1}, {7, 2, 0, 0, "+11.5 dB", 86}, {5, 6, 0, 0, "1 kHz", 66}, {5, 6, 0, 0, "894 Hz", 64}, {5, 6, 0, 0, "50 kHz", -1}, {7, 2, 0, 0, "-24.1 dB", 16}, {7, 1, 0, 0, "10 dB", -1}, {7, AMP + 6, 0, 0, "10 dB", 102}, {7, AMP + 6, 0, 0, "10", 74},
            {7, 1, 0, 0, "+1.38 kHz", 96}, {7, 1, 0, 0, "-1.24 kHz", 0}, {7, 1, 0, 0, "0 Hz", 64}, {7, 3, 0, 0, "+24.6 dB", 96}, {7, 6, 0, 0, "1.57 rad", 64}, {5, 3, 0, 0, "3.12 rad", 127},
            {1, 1, 0, 0, "pink", 64}, {1, 1, 0, 0, "red 50%", 96}, {1, 1, 0, 0, "White", 0}, {1, 1, 0, 0, "pink 200%", -1}, {4, 3, 0, 0, "pulse", 127}, {4, 3, 0, 0, "saw", 0}, {4, 6, 0, 0, "-6 dB", 127},
            {2, 4, 0, 0, "66.8%", 64}, {2, 4, 0, 0, "+2.5 dB", -1}, {9, 1, 0, 0, "888\xe2\x80\x93" "2.8k", 64}, {9, 1, 0, 0, "open", 0}, {9, 1, 0, 0, "1 kHz", -1}, {12, 0, 0, 0, "tri", 64}, {12, 0, 0, 0, "sqr 50%", 96}, {12, 1, 0, 0, "50%", 63.5}, {1, 7, 0, 0, "10", 74}, {2, 2, 0, 0, "64", 64}, {4, 5, 0, 0, "64", 64},
         };
         for (unsigned i = 0; i < sizeof typed / sizeof typed[0]; ++i) {
            const clap_plugin_t *b = create(typed[i].machine);
            const clap_plugin_params_t *pb = b->get_extension(b, CLAP_EXT_PARAMS);
            if (typed[i].with) set_params(b, (Set[]){{typed[i].with, typed[i].by}}, 1);
            v = -1;
            const bool ok = pb->text_to_value(b, (clap_id)typed[i].id, typed[i].typed, &v);
            CHECK(ok ? fabs(v - typed[i].v) < 1e-9 && !signbit(v) : typed[i].v == -1, "machine %d knob %d typed '%s' with %g: %g, not %g", typed[i].machine, typed[i].id, typed[i].typed, typed[i].by, ok ? v : -1, typed[i].v);
            b->destroy(b);
         }
         /* the host hears of DWID's text when DBAS moves, of DPTH's and ADD's when PAGE, DEST or WAVE do, and of no other's */
         for (int i = 0; i < 400; ++i) at_tempo(e, 120, 4, 4);
         static const int moves[] = {EFX + 6, LFO + 1, LFO + 3, LFO + 8 + 1, LFO + 16 + 3, ASSIGN + 1, ASSIGN + 10};
         for (unsigned i = 0; i < sizeof moves / sizeof moves[0]; ++i) {
            pe->get_value(e, (clap_id)moves[i], &v);
            set_params(e, (Set[]){{moves[i], v}}, 1);
            CHECK(at_tempo(e, 120, 4, 4) == 0, "%d did not move", moves[i]);
            set_params(e, (Set[]){{moves[i], v < 3 ? v + 1 : v - 1}}, 1);
            CHECK(at_tempo(e, 120, 4, 4) == 1, "%d moved a text", moves[i]);
            for (int k = 0; k < 200; ++k) at_tempo(e, 120, 4, 4);
         }
         for (int i = 0; i < 2; ++i) {
            callbacks = text_rescans = 0;
            set_params(e, (Set[]){{i ? ASSIGN + 3 : LFO, 1}}, 1);
            CHECK(callbacks == 1, "PAGE changed a text");
            e->on_main_thread(e);
            CHECK(text_rescans == 1, "a rescan of the texts");
         }
         set_params(e, (Set[]){{EFX, 3}, {EFX + 1, 3}, {EFX + 2, 3}, {EFX + 4, 3}, {EFX + 5, 3}, {EFX + 7, 3}, {1, 3}, {4, 3}, {7, 3}, {LFO + 2, 1}, {LFO + 6, 3}, {LFO + 7, 3}, {ASSIGN + 2, 3}}, 13);
         int asked = 0;
         for (int i = 0; i < 200; ++i) asked += at_tempo(e, 120, 4, 4);
         CHECK(!asked, "asked %d times for nothing", asked);
         /* Hide Precise Values hides these too */
         set_params(e, (Set[]){{LFO, 0}, {LFO + 1, 4}, {ASSIGN, 0}}, 3);
         CHECK(pe->value_to_text(e, LFO + 7, 64, t, sizeof t) && strchr(t, '(') && pe->value_to_text(e, ASSIGN + 2, 64, t, sizeof t) && strchr(t, '('), "on PTCH");
         CHECK(!system(folder), "folder");
         FILE *f = fopen(settings, "w");
         CHECK(f && fputs("hide_precise 1\n", f) >= 0 && !fclose(f), "settings");
         const clap_plugin_t *q = create(0);
         q->destroy(q);
         for (int id = 0; id < NPARAM; ++id) CHECK(pe->value_to_text(e, (clap_id)id, 64, t, sizeof t) && !strchr(t, '('), "hidden knob %d: %s", id, t);
         CHECK(pe->value_to_text(e, LFO + 7, 64, t, sizeof t) && !strcmp(t, "64") && pe->value_to_text(e, ASSIGN + 2, 100, t, sizeof t) && !strcmp(t, "+36") && pe->value_to_text(e, 7, 64.96, t, sizeof t) && !strcmp(t, "+1.0"), "the unit's own: %s", t);
         CHECK(pe->text_to_value(e, EFX, "810 Hz", &v) && v == 64 && pe->text_to_value(e, LFO + 7, "3.09 st", &v) && v == 64, "typed while hidden: %g", v);
         CHECK(!unlink(settings), "unlink");
         q = create(0);
         q->destroy(q);
         e->stop_processing(e); e->deactivate(e); e->destroy(e);
      }
      /* KIT ASSIGN: a cleared kit's rows, their names, and DEST read on its row's PAGE */
      {
         static const double def[12] = {2, 5, 64, 0, 0, 64, 1, 0, 64, 0, 0, 64};
         static const char *const names[12] = {"VEL 1 PAGE", "VEL 1 DEST", "VEL 1 ADD", "VEL 2 PAGE", "VEL 2 DEST", "VEL 2 ADD",
                                               "KEY 1 PAGE", "KEY 1 DEST", "KEY 1 ADD", "KEY 2 PAGE", "KEY 2 DEST", "KEY 2 ADD"};
         for (int i = 0; i < 12; ++i) {
            clap_param_info_t info;
            double x;
            CHECK(pa->get_info(p, ASSIGN + i, &info) && !strcmp(info.name, names[i]) && !strcmp(info.module, "ASSIGN"), "ASSIGN %d: %s", i, info.name);
            CHECK(info.default_value == def[i] && pa->get_value(p, ASSIGN + i, &x) && x == def[i], "ASSIGN %d default", i);
            CHECK((info.flags & CLAP_PARAM_IS_STEPPED) && !(info.flags & CLAP_PARAM_IS_MODULATABLE), "ASSIGN %d flags", i);
            CHECK(info.max_value == (i % 3 == 0 ? 8 : i % 3 == 1 ? 7 : 127), "ASSIGN %d range", i);
         }
         CHECK(pa->value_to_text(p, ASSIGN, 2, t, sizeof t) && !strcmp(t, "AMP"), "VEL 1 PAGE: %s", t);
         CHECK(pa->value_to_text(p, ASSIGN + 1, 5, t, sizeof t) && !strcmp(t, "VOL"), "VEL 1 DEST: %s", t);
         CHECK(pa->value_to_text(p, ASSIGN + 7, 0, t, sizeof t) && !strcmp(t, "UNIL"), "KEY 1 DEST on SYNT: %s", t);
         CHECK(pa->value_to_text(p, ASSIGN + 10, 3, t, sizeof t) && !strcmp(t, "1OCT"), "KEY 2 DEST on PTCH: %s", t);
         CHECK(pa->value_to_text(p, ASSIGN + 2, 0, t, sizeof t) && !strcmp(t, "-64"), "ADD -64: %s", t);
         CHECK(pa->value_to_text(p, ASSIGN + 2, 127, t, sizeof t) && !strcmp(t, "+63"), "ADD +63: %s", t);
         double v;
         CHECK(pa->text_to_value(p, ASSIGN + 2, "-10", &v) && v == 54, "typed ADD");
         CHECK(pa->value_to_text(p, ASSIGN + 2, 64, t, sizeof t) && !strcmp(t, "0"), "ADD 0 has no sign: %s", t);
         CHECK(pa->text_to_value(p, ASSIGN + 2, "+0", &v) && v == 64 && pa->text_to_value(p, ASSIGN + 2, "0", &v) && v == 64, "typed ADD 0");
         CHECK(pa->text_to_value(p, ASSIGN + 6, "lfo2", &v) && v == 6, "typed PAGE");
         set_params(p, (Set[]){{ASSIGN + 6, 4}}, 1);
         CHECK(pa->value_to_text(p, ASSIGN + 7, 3, t, sizeof t) && !strcmp(t, "DTIM"), "KEY 1 DEST on EFFX: %s", t);
         set_params(p, (Set[]){{ASSIGN + 6, 1}}, 1);
      }

      /* state */
      set_params(p, (Set[]){{SYN, 33}, {FILT + 1, 77}, {EFX + 3, 21}, {LFO + 8 + 3, 5}, {LEVEL, 90}, {HPKEY, 0}, {ASSIGN + 2, 100}, {ASSIGN + 9, 7}}, 8);
      Buffer b = {{0}, 0, 0};
      clap_ostream_t os = {&b, buf_write};
      clap_istream_t is = {&b, buf_read};
      const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
      CHECK(st->save(p, &os) && b.size == STATE_SIZE, "save");
      const clap_plugin_t *q = create(2);
      const clap_plugin_state_t *sq = q->get_extension(q, CLAP_EXT_STATE);
      const clap_plugin_params_t *pq = q->get_extension(q, CLAP_EXT_PARAMS);
      CHECK(sq->load(q, &is), "load");
      for (uint32_t i = 0; i < NPARAM; ++i) { double x, y; pa->get_value(p, i, &x); pq->get_value(q, i, &y); CHECK(x == y, "state param %u", i); }
      const clap_plugin_t *other = create(3);
      b.pos = 0;
      CHECK(!((const clap_plugin_state_t *)other->get_extension(other, CLAP_EXT_STATE))->load(other, &is), "another machine's state");
      other->destroy(other);
      b.pos = 0; b.data[7] = 10;
      CHECK(!sq->load(q, &is), "unknown version");
      b.pos = 0; b.data[7] = 2; memset(b.data + 8 + 8 * LEVEL, 0xff, 8);
      CHECK(!sq->load(q, &is), "NaN value");
      /* a state saved by 0.1.0: 61 parameters, no pattern */
      {
         Buffer a = {{0}, 0, 0}, c = {{0}, 0, 0};
         clap_ostream_t oa = {&a, buf_write}, oc = {&c, buf_write};
         clap_istream_t ia = {&a, buf_read};
         CHECK(st->save(p, &oa), "save");
         a.data[7] = 1;
         a.size = 8 + 8 * 61;
         CHECK(sq->load(q, &ia), "load a 0.1.0 state");
         for (uint32_t i = 0; i < 61; ++i) { double x, y; pa->get_value(p, i, &x); pq->get_value(q, i, &y); CHECK(x == y, "0.1.0 param %u", i); }
         double x;
         pq->get_value(q, POLY, &x); CHECK(x == 0, "POLY default");
         for (int i = TRIG_SYN; i <= TRIG_LFO; ++i) { pq->get_value(q, (clap_id)i, &x); CHECK(x == 1, "MIDI TRIG default"); }
         CHECK(sq->save(q, &oc), "save");
         for (int i = 0; i < 8; ++i) CHECK(!c.data[PAT + i], "no trigs");
         CHECK(c.data[PAT + 8] == 16 && c.data[PAT + 9] == 0, "16 steps at 1X");
         for (int i = 0; i < 64 * 56; ++i) CHECK(c.data[PAT + 10 + i] == 0xff, "no locks");
         pq->get_value(q, LOCK_END, &x); CHECK(x == 1, "NOTE ENDS default");
         a.pos = 0; a.size = 8 + 8 * 61 - 1;
         CHECK(!sq->load(q, &ia), "a short state");
         /* states saved by 0.2.0 (65 parameters) and 0.3/0.4 (66): a 16-step pattern, two trig bytes */
         for (int version = 2; version <= 3; ++version) {
            const int count = version == 2 ? 65 : ASSIGN;
            Buffer old = {{0}, 0, 0}, back = {{0}, 0, 0};
            clap_ostream_t ov = {&old, buf_write}, ob = {&back, buf_write};
            clap_istream_t iv = {&old, buf_read};
            CHECK(st->save(p, &ov), "save");
            uint8_t *pat = old.data + 8 + 8 * count;
            memset(pat, 0xff, 2 + 16 * 56);
            pat[0] = 0x21; pat[1] = 0x80;
            pat[2 + 7 * 56 + AMP + 5] = 33;
            old.data[7] = (uint8_t)version;
            old.size = 8 + 8 * count + 2 + 16 * 56;
            CHECK(sq->load(q, &iv), "load a version %d state", version);
            pq->get_value(q, LOCK_END, &x); CHECK(version == 3 || x == 1, "0.2.0: NOTE ENDS default");
            CHECK(sq->save(q, &ob), "save");
            const uint8_t *r2 = back.data + PAT;
            CHECK(r2[0] == 0x21 && r2[1] == 0x80 && !r2[2] && r2[8] == 16 && r2[9] == 0, "version %d pattern head", version);
            CHECK(r2[10 + 7 * 56 + AMP + 5] == 33 && (int8_t)r2[10 + 16 * 56 + AMP + 5] == -1, "version %d locks", version);
            old.pos = 0; old.size--;
            CHECK(!sq->load(q, &iv), "a short version %d state", version);
         }
         /* a lock out of range, a length or speed out of range */
         a.pos = 0; a.size = c.size; memcpy(a.data, c.data, c.size); a.data[PAT + 10 + LFO] = 100;   /* LFO PAGE has 9 entries */
         CHECK(!sq->load(q, &ia), "lock out of range");
         const int bad[4][2] = {{8, 1}, {8, 65}, {9, 4}, {9, 0xff}};
         for (int i = 0; i < 4; ++i) {
            a.pos = 0; memcpy(a.data, c.data, c.size); a.data[PAT + bad[i][0]] = (uint8_t)bad[i][1];
            CHECK(!sq->load(q, &ia), "pattern byte %d = %d", bad[i][0], bad[i][1]);
         }
         a.pos = 0; memcpy(a.data, c.data, c.size); a.data[PAT + 8] = 64; a.data[PAT + 9] = 3; a.data[PAT + 7] = 0x80; a.data[PAT + 10 + 63 * 56 + AMP] = 5;
         CHECK(sq->load(q, &ia), "a 64-step pattern at 3/2X");
         Buffer d = {{0}, 0, 0};
         clap_ostream_t od = {&d, buf_write};
         CHECK(sq->save(q, &od) && !memcmp(d.data + PAT, a.data + PAT, 10 + 64 * 56), "64 steps round trip");
         /* a state saved by 0.5: 66 parameters and 64 steps; KIT ASSIGN's rows come back as a cleared kit's */
         {
            Buffer v4 = {{0}, 0, 0};
            clap_istream_t i4 = {&v4, buf_read};
            memcpy(v4.data, a.data, 8 + 8 * ASSIGN);
            memcpy(v4.data + 8 + 8 * ASSIGN, a.data + PAT, 10 + 64 * 56);
            v4.data[7] = 4;
            v4.size = 8 + 8 * ASSIGN + 10 + 64 * 56;
            CHECK(sq->load(q, &i4), "load a 0.5 state");
            pq->get_value(q, ASSIGN + 2, &x); CHECK(x == 64, "0.5: VEL 1 ADD default");
            pq->get_value(q, ASSIGN + 9, &x); CHECK(x == 0, "0.5: KEY 2 PAGE default");
            pq->get_value(q, HPKEY, &x); CHECK(x == 0, "0.5: HP KEY kept");
            Buffer e = {{0}, 0, 0};
            clap_ostream_t oe = {&e, buf_write};
            CHECK(sq->save(q, &oe) && e.data[7] == 6 && !memcmp(e.data + PAT, a.data + PAT, 10 + 64 * 56), "0.5 pattern kept");
            v4.pos = 0; v4.size--;
            CHECK(!sq->load(q, &i4), "a short 0.5 state");
         }
         /* the editor's width: none until it is opened; kept; fitted to what the editor can have; not in a preset,
            and none in a state saved by 0.6 to 0.8.3 */
         {
            const clap_plugin_state_context_t *cq = q->get_extension(q, CLAP_EXT_STATE_CONTEXT);
            const struct { int version, in; uint32_t from, to; int out; } w[] = {
               {6, 0, 0, 0, 0}, {6, 1710, 0, 0, 1710}, {6, 5000, 0, 0, 2736}, {6, 10, 0, 0, 684}, {6, 700, 0, 0, 700}, {5, 0, 0, 0, 0},
               {6, 1710, CLAP_STATE_CONTEXT_FOR_PROJECT, CLAP_STATE_CONTEXT_FOR_DUPLICATE, 1710},
               {6, 1500, CLAP_STATE_CONTEXT_FOR_PRESET, 0, 1710},                                /* a preset leaves it alone */
               {6, 1500, CLAP_STATE_CONTEXT_FOR_DUPLICATE, CLAP_STATE_CONTEXT_FOR_PRESET, 0},   /* and is saved without one */
            };
            CHECK(cq, "state-context");
            for (int i = 0; i < (int)(sizeof w / sizeof *w); ++i) {
               Buffer in = c, back = {{0}, 0, 0};
               clap_istream_t ii = {&in, buf_read};
               clap_ostream_t ob = {&back, buf_write};
               in.pos = 0;
               in.data[7] = (uint8_t)w[i].version;
               in.size = w[i].version < 6 ? WIDTH : STATE_SIZE;
               in.data[WIDTH] = (uint8_t)w[i].in; in.data[WIDTH + 1] = (uint8_t)(w[i].in >> 8);
               CHECK(w[i].from ? cq->load(q, &ii, w[i].from) : sq->load(q, &ii), "width %d load", i);
               CHECK((w[i].to ? cq->save(q, &ob, w[i].to) : sq->save(q, &ob)) && back.size == STATE_SIZE, "width %d save", i);
               const int got = back.data[WIDTH] | back.data[WIDTH + 1] << 8;
               CHECK(got == w[i].out, "width %d: %d", i, got);
            }
         }
         /* KEYBOARD CAPTURE kept off by DEFAULT: version 8, one byte more, never in a preset, which leaves it alone; bit 1 is version 7's
            note 0, an effect's only; anything else is no state */
         {
            const clap_plugin_state_context_t *cq = q->get_extension(q, CLAP_EXT_STATE_CONTEXT);
            Buffer (^state)(const Buffer *, int, int, int) = ^Buffer(const Buffer *from, int version, int flags, int size) {
               Buffer x = *from;
               x.pos = 0; x.data[7] = (uint8_t)version; x.size = (uint64_t)size;
               if (size > STATE_SIZE) x.data[STATE_SIZE] = (uint8_t)flags;
               return x;
            };
            Buffer (^saved)(const clap_plugin_t *, uint32_t) = ^Buffer(const clap_plugin_t *x, uint32_t context) {
               Buffer o = {{0}, 0, 0};
               clap_ostream_t oo = {&o, buf_write};
               CHECK(((const clap_plugin_state_context_t *)x->get_extension(x, CLAP_EXT_STATE_CONTEXT))->save(x, &oo, context), "save");
               return o;
            };
            bool (^loads)(const clap_plugin_t *, Buffer, uint32_t) = ^bool(const clap_plugin_t *x, Buffer in, uint32_t context) {
               clap_istream_t ii = {&in, buf_read};
               return ((const clap_plugin_state_context_t *)x->get_extension(x, CLAP_EXT_STATE_CONTEXT))->load(x, &ii, context);
            };
            const uint32_t PROJECT = CLAP_STATE_CONTEXT_FOR_PROJECT, PRESET = CLAP_STATE_CONTEXT_FOR_PRESET;
            CHECK(cq && c.data[7] == 6 && c.size == STATE_SIZE, "a version 6 state to start from");
            CHECK(loads(q, state(&c, 8, 1, STATE_SIZE + 1), PROJECT), "load version 8");
            Buffer o = saved(q, PROJECT);
            CHECK(o.size == STATE_SIZE + 1 && o.data[7] == 8 && o.data[STATE_SIZE] == 1 && !memcmp(o.data + 8, c.data + 8, STATE_SIZE - 8), "saved: %d bytes, version %d", (int)o.size, o.data[7]);
            o = saved(q, PRESET);
            CHECK(o.size == STATE_SIZE && o.data[7] == 6, "a preset with it: %d bytes, version %d", (int)o.size, o.data[7]);
            CHECK(loads(q, state(&c, 6, 0, STATE_SIZE), PRESET) && saved(q, PROJECT).data[7] == 8, "a preset's load forgot it");
            CHECK(loads(q, state(&c, 6, 0, STATE_SIZE), PROJECT) && (o = saved(q, PROJECT)).size == STATE_SIZE && o.data[7] == 6, "a project's load kept it");
            CHECK(loads(q, state(&c, 8, 0, STATE_SIZE + 1), PROJECT) && saved(q, PROJECT).data[7] == 6, "version 8 with no bit");
            static const struct { int version, flags, size; } no[] = {{8, 1, STATE_SIZE}, {8, 1, STATE_SIZE + 2}, {8, 4, STATE_SIZE + 1}, {8, 0x81, STATE_SIZE + 1},
                                                                         {8, 3, STATE_SIZE + 1}, {6, 1, STATE_SIZE + 1}, {7, 0, STATE_SIZE}, {10, 1, STATE_SIZE + 1}};
            for (int i = 0; i < (int)(sizeof no / sizeof *no); ++i)
               CHECK(!loads(q, state(&c, no[i].version, no[i].flags, no[i].size), PROJECT), "refused %d: version %d, bits %d, %d bytes", i, no[i].version, no[i].flags, no[i].size);
            /* an effect: bit 1 is its note 0, as version 7 */
            const clap_plugin_t *fx = create(FX0 + 1);
            Buffer e = saved(fx, PROJECT);
            CHECK(e.size == STATE_SIZE && e.data[7] == 7, "a new effect saves version %d", e.data[7]);
            for (int bits = 1; bits <= 3; bits += 2) {
               CHECK(loads(fx, state(&e, 8, bits, STATE_SIZE + 1), PROJECT), "effect, bits %d", bits);
               o = saved(fx, PROJECT);
               CHECK(o.size == STATE_SIZE + 1 && o.data[7] == 8 && o.data[STATE_SIZE] == bits, "effect, bits %d saved %d", bits, o.data[STATE_SIZE]);
               o = saved(fx, PRESET);
               CHECK(o.size == STATE_SIZE && o.data[7] == (bits & 2 ? 7 : 6), "effect, bits %d: a preset of version %d", bits, o.data[7]);
            }
            fx->destroy(fx);
         }
      }
      q->destroy(q);
      p->destroy(p);
   }

   /* every synth machine sounds and fades, at 44.1 and 48 kHz */
   for (int m = 0; m < FX0; ++m)
      for (int rt = 0; rt < 2; ++rt) {
         render(m, NULL, 0, 60, 22050, rt ? 48000 : 44100, l, r, N);
         CHECK(rms(l, 1000, 20000) > 1e-4, "machine %d rate %d silent", m, rt);
         CHECK(rms(l, N - 8000, N) < rms(l, 1000, 20000) * 0.2, "machine %d rate %d does not fade", m, rt);
      }
   {
      const clap_plugin_t *p = create(2);
      const clap_plugin_latency_t *lat = p->get_extension(p, CLAP_EXT_LATENCY);
      p->activate(p, 44100, 1, 512); CHECK(lat->get(p) == 0, "latency at 44.1"); p->deactivate(p);
      p->activate(p, 48000, 1, 512); CHECK(lat->get(p) > 0 && lat->get(p) < 200, "latency at 48"); p->deactivate(p);
      p->destroy(p);
   }

   /* each section is in the path (SWAVE SAW) */
   render(2, NULL, 0, 48, 66150, 44100, base_l, base_r, N);
   static const struct { const char *name; Set s; } sections[] = {
      {"EQ", {EFX + 1, 110}}, {"filter", {FILT + 1, 40}}, {"DIST", {AMP + 4, 120}}, {"SRR", {EFX + 2, 60}},
      {"delay", {EFX + 4, 127}}, {"LEVEL", {LEVEL, 50}}, {"PAN", {AMP + 6, 10}}, {"VOL", {AMP + 5, 30}},
   };
   for (unsigned i = 0; i < sizeof sections / sizeof sections[0]; ++i) {
      render(2, &sections[i].s, 1, 48, 66150, 44100, l, r, N);
      CHECK(diff(l, base_l, 2000, N) > 1e-4, "%s has no effect", sections[i].name);
   }
   /* TRK LV's modulation is not slewed (the knob's own value is, as on the unit): -127 silences the track within two
      frames, 0 brings it back as fast. The slew it went through before 0.21.1 / 0.23.1 took about 30 ms. */
   {
      lv_mod.at[0] = 20000; lv_mod.amount[0] = -127; lv_mod.at[1] = 30000; lv_mod.amount[1] = 0;
      const Set sustain[1] = {{AMP + 2, 127}};   /* DEC 127: the note holds its level */
      render(2, sustain, 1, 48, 66150, 44100, l, r, N);
      lv_mod.at[0] = lv_mod.at[1] = -1;
      const double before = rms(l, 15000, 20000), off = rms(l, 20000 + 120, 30000), back = rms(l, 30000 + 120, 35000);
      CHECK(before > 1e-3 && off == 0 && fabs(back / before - 1) < 0.05, "TRK LV modulated: %g, %g, %g", before, off, back);
   }
   /* the delay's echoes outlast the note */
   {
      const Set echo[3] = {{EFX + 4, 127}, {EFX + 5, 90}, {AMP + 3, 10}}, dry[2] = {{EFX + 4, 64}, {AMP + 3, 10}};
      render(2, dry, 2, 60, 6000, 44100, base_l, base_r, N);
      render(2, echo, 3, 60, 6000, 44100, l, r, N);
      CHECK(rms(l, 40000, N) > 20 * rms(base_l, 40000, N) + 1e-5, "no echoes");
   }
   /* key tracking: a high note through a low filter */
   {
      const Set on[1] = {{FILT + 1, 30}}, off[2] = {{FILT + 1, 30}, {LPKEY, 0}};
      render(2, on, 1, 96, 66150, 44100, base_l, base_r, N);
      render(2, off, 2, 96, 66150, 44100, l, r, N);
      CHECK(rms(base_l, 2000, 30000) > 2 * rms(l, 2000, 30000), "LP KEY: %g vs %g", rms(base_l, 2000, 30000), rms(l, 2000, 30000));
   }
   /* KIT ASSIGN: velocity and key move their rows' targets, and do nothing at ADD 0 (the default) */
   {
      note_vel = 0.25;
      render(2, NULL, 0, 60, 22050, 44100, base_l, base_r, N);
      note_vel = 1.0;
      render(2, NULL, 0, 60, 22050, 44100, l, r, N);
      CHECK(!memcmp(base_l, l, sizeof l), "velocity changed the sound at ADD 0");
      const Set vel[1] = {{ASSIGN + 2, 127}};   /* VEL 1: AMP VOL, ADD +63 */
      static float soft[N], loud[N], tmp[N];
      note_vel = 0.25;
      render(2, vel, 1, 60, 22050, 44100, soft, tmp, N);
      note_vel = 1.0;
      render(2, vel, 1, 60, 22050, 44100, loud, tmp, N);
      const double r0 = rms(l, 2000, 20000), r1 = rms(soft, 2000, 20000), r2 = rms(loud, 2000, 20000);
      CHECK(r2 > 1.2 * r1 && r1 > 1.2 * r0, "VEL to VOL: %g %g %g", r0, r1, r2);
      /* KEY 2 on PTCH 1OCT, ADD +63: note 60 adds 60 x 63 x 48 to word 30, 0.48 octave */
      const Set key[3] = {{ASSIGN + 10, 3}, {ASSIGN + 11, 127}, {AMP + 2, 127}}, plain[1] = {{AMP + 2, 127}};
      render(0, plain, 1, 60, 30000, 44100, base_l, base_r, N);
      render(0, key, 3, 60, 30000, 44100, l, r, N);
      const double ratio = (double)crossings(l, 4000, 28000) / crossings(base_l, 4000, 28000);
      CHECK(fabs(ratio - pow(2, 60 * 63 * 48 / 65536.0 * 352 / 2048)) < 0.02, "KEY to PTCH: ratio %g", ratio);
   }

   /* LFOs: one on the filter moves the sound; another on the first one's depth changes that */
   {
      const Set still[2] = {{AMP + 2, 127}, {FILT + 1, 50}};   /* DEC 127 holds the note, so only the LFO moves it */
      const Set moving[8] = {{AMP + 2, 127}, {FILT + 1, 50}, {LFO, 3}, {LFO + 1, 1}, {LFO + 3, 0}, {LFO + 4, 3}, {LFO + 5, 64}, {LFO + 7, 90}};
      const Set both[14] = {{AMP + 2, 127}, {FILT + 1, 50}, {LFO, 3}, {LFO + 1, 1}, {LFO + 3, 0}, {LFO + 4, 3}, {LFO + 5, 64}, {LFO + 7, 90},
                            {LFO + 8, 5}, {LFO + 9, 7}, {LFO + 11, 4}, {LFO + 12, 2}, {LFO + 13, 40}, {LFO + 15, 127}};
      render(2, still, 2, 48, 88000, 44100, base_l, base_r, N);
      render(2, moving, 8, 48, 88000, 44100, l, r, N);
      const double w0 = wobble(base_l, 8000, N), w1 = wobble(l, 8000, N);
      CHECK(w1 > 3 * w0, "LFO on FILT: %g vs %g", w1, w0);
      static float m2[N], m3[N];
      render(2, both, 14, 48, 88000, 44100, m2, m3, N);
      CHECK(diff(m2, l, 8000, N) > 1e-3, "LFO2 on LFO1's DPTH has no effect");
   }

   /* POLY: six whole tracks */
   {
      static float a[7][N], tmp[N], sum[N];
      static const int keys[7] = {40, 47, 52, 59, 64, 71, 76};
      const Set poly[1] = {{POLY, 1}};
      for (int mm = 2; mm <= 5; mm += 3) {
         render(mm, NULL, 0, 60, 22050, 44100, base_l, base_r, N);
         render(mm, poly, 1, 60, 22050, 44100, l, r, N);
         CHECK(!memcmp(base_l, l, sizeof l), "machine %d: one POLY note is not the mono note", mm);
         for (int i = 0; i < 7; ++i) render(mm, NULL, 0, keys[i], 22050, 44100, a[i], tmp, N);
         Sched off[14];   /* each key's on and off */
         for (int i = 0; i < 7; ++i) { off[2 * i] = (Sched){100, keys[i], 1}; off[2 * i + 1] = (Sched){100 + 22050, keys[i], 0}; }
         schedule(mm, poly, 1, off, 6, NULL, l, r, N);
         memset(sum, 0, sizeof sum);
         for (int i = 0; i < 3; ++i) for (int n = 0; n < N; ++n) sum[n] += a[i][n];
         double worst = 0; for (int n = 0; n < N; ++n) worst = fmax(worst, fabs(sum[n] - l[n]));
         CHECK(worst < 1e-5, "machine %d: a chord is not the sum of its notes (%g)", mm, worst);
         /* seven notes at once: the first is stolen, the last six sound */
         schedule(mm, poly, 1, off, 14, NULL, l, r, N);
         memset(sum, 0, sizeof sum);
         for (int i = 1; i < 7; ++i) for (int n = 0; n < N; ++n) sum[n] += a[i][n];
         worst = 0; for (int n = 0; n < N; ++n) worst = fmax(worst, fabs(sum[n] - l[n]));
         CHECK(worst < 1e-5, "machine %d: voice stealing (%g)", mm, worst);
      }
   }

   /* the MIDI TRIG switches */
   {
      const Sched two[2] = {{100, 48, 1}, {30000, 55, 1}};
      Set a[10] = {{AMP + 2, 110}, {FILT + 1, 35}, {FILT + 5, 50}, {FILT + 7, 127}, {LFO, 3}, {LFO + 1, 1}, {LFO + 2, 1}, {LFO + 5, 8}, {LFO + 7, 60}, {TRIG_SYN, 1}};
      schedule(2, a, 10, two, 2, NULL, base_l, base_r, N);
      CHECK(rms(base_l, 2000, 20000) > 1e-3, "all on sounds");
      a[9] = (Set){TRIG_SYN, 0};
      schedule(2, a, 10, two, 2, NULL, l, r, N);
      CHECK(rms(l, 0, N) < 1e-7, "SYN off: a note must not sound (%g)", rms(l, 0, N));
      a[9] = (Set){TRIG_FILT, 0};
      schedule(2, a, 10, two, 2, NULL, l, r, N);
      CHECK(rms(l, 2000, 20000) > 1e-3 && diff(l, base_l, 2000, 20000) > 1e-4, "FILT off must change the sound");
      a[9] = (Set){TRIG_LFO, 0};
      schedule(2, a, 10, two, 2, NULL, l, r, N);
      CHECK(diff(l, base_l, 32000, 60000) > 1e-4, "LFO off: the second note must not restart the LFO");
   }

   /* the trigs, from the transport. A step at 120 BPM is 5512.5 frames. */
   {
      const int S = 5513;
      Set hold[3] = {{AMP + 2, 127}, {AMP + 3, 10}, {LEVEL, 100}};   /* DEC 127: a note sounds until it ends */
      const Sched key[1] = {{100, 48, 1}};
      Pattern pt = {0};

      /* a trig plays no note, with or without an earlier MIDI note */
      pt.trig = 0xffff;
      schedule(2, hold, 3, NULL, 0, &pt, l, r, N);
      CHECK(rms(l, 0, N) < 1e-7, "trigs alone must be silent: %g", rms(l, 0, N));
      {
         const Sched gone[2] = {{100, 48, 1}, {400, 48, 0}};
         Set shortnote[3] = {{AMP + 2, 40}, {AMP + 3, 10}, {LEVEL, 100}};
         schedule(2, shortnote, 3, gone, 2, &pt, l, r, N);
         CHECK(rms(l, 8 * S, N) < 1e-6, "a trig must not replay the last note: %g", rms(l, 8 * S, N));
      }
      /* a trig restarts the filter envelope of a held note, and leaves the sound alone before it */
      {
         Set f[6] = {{AMP + 2, 127}, {AMP + 3, 10}, {FILT + 1, 35}, {FILT + 5, 50}, {FILT + 7, 127}, {LEVEL, 100}};
         pt = (Pattern){0};
         schedule(2, f, 6, key, 1, &pt, base_l, base_r, N);
         pt.trig = 1 << 8;
         schedule(2, f, 6, key, 1, &pt, l, r, N);
         CHECK(diff(l, base_l, 200, 8 * S - 200) < 1e-7, "no change before the trig");
         CHECK(diff(l, base_l, 8 * S + 200, 11 * S) > 1e-4, "a trig must restart the filter envelope");
      }
      /* and the LFOs, in TRIG mode */
      {
         Set w[9] = {{AMP + 2, 127}, {FILT + 1, 50}, {LFO, 3}, {LFO + 1, 1}, {LFO + 2, 1}, {LFO + 5, 8}, {LFO + 7, 90}, {TRIG_LFO, 0}, {LEVEL, 100}};
         pt = (Pattern){0};
         schedule(2, w, 9, key, 1, &pt, base_l, base_r, N);
         pt.trig = 1 << 8;
         schedule(2, w, 9, key, 1, &pt, l, r, N);
         CHECK(diff(l, base_l, 8 * S + 800, N) > 1e-4, "a trig must restart the LFO");
      }

      /* a lock, then the kit value at the next AMP trig (pitchless here: the held note's pitch goes on) */
      pt = (Pattern){1 << 0 | 1 << 8, {{0, AMP + 5, 0}}, 1, .amp = 1 << 0 | 1 << 8};
      schedule(2, hold, 3, key, 1, &pt, l, r, N);
      CHECK(rms(l, 400, 8 * S - 400) < 1e-6, "VOL locked to 0: %g", rms(l, 400, 8 * S - 400));
      CHECK(rms(l, 8 * S + 600, 10 * S) > 1e-3, "the kit VOL returns at the next trig");

      /* a trigless lock acts at its step and holds until the next AMP trig */
      pt = (Pattern){1 << 8, {{4, AMP + 5, 0}}, 1, .amp = 1 << 8};
      schedule(2, hold, 3, key, 1, &pt, l, r, N);
      CHECK(rms(l, 800, 4 * S - 200) > 1e-3, "before the trigless lock");
      CHECK(rms(l, 4 * S + 800, 8 * S - 200) < 1e-5, "after the trigless lock: %g", rms(l, 4 * S + 800, 8 * S - 200));
      CHECK(rms(l, 8 * S + 800, 10 * S) > 1e-3, "back at the next trig");

      /* notes from the steps (version 11): a pitch with AMP, FILT and LFO plays the machine at velocity 100, no MIDI note needed;
       * the step after's note ends it first (an octave up here) */
      {
         Set n[3] = {{AMP + 2, 127}, {AMP + 3, 0}, {LEVEL, 100}};   /* DEC 127: a note sounds until it ends; REL 0: it ends at once */
         pt = (Pattern){1 << 0 | 1 << 8, .amp = 1 << 0 | 1 << 8, .note = {{0, 60}, {8, 72}}, .nnote = 2};
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         const int c4 = crossings(l, 2000, 2000 + 4 * S), c5 = crossings(l, 8 * S + 2000, 12 * S + 2000);
         CHECK(rms(l, 400, 8 * S - 400) > 1e-3 && rms(l, 8 * S + 400, 16 * S - 400) > 1e-3, "notes from the steps: %g %g", rms(l, 400, 8 * S - 400), rms(l, 8 * S + 400, 16 * S - 400));
         CHECK(c4 > 25 && fabs((double)c5 / c4 - 2) < 0.1, "an octave up on step 8: %d, then %d crossings", c4, c5);
         /* MIDI TRIGS are the host's notes' alone */
         Set off[4] = {{AMP + 2, 127}, {AMP + 3, 0}, {LEVEL, 100}, {TRIG_SYN, 0}};
         schedule(2, off, 4, NULL, 0, &pt, base_l, base_r, N);
         CHECK(diff(l, base_l, 0, N) < 1e-7, "MIDI TRIG AMP off silenced a step's note");
         /* NOTE OFF ends it, and a pitchless AMP trig plays the last pitch again */
         pt = (Pattern){1 << 0, .amp = 1 << 0 | 1 << 8, .off = 1 << 4, .note = {{0, 60}}, .nnote = 1};
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         CHECK(rms(l, 400, 4 * S - 400) > 1e-3 && rms(l, 4 * S + 3000, 8 * S - 400) < 1e-5 && rms(l, 8 * S + 400, 12 * S) > 1e-3,
               "NOTE OFF on step 4, AMP on 8: %g %g %g", rms(l, 400, 4 * S - 400), rms(l, 4 * S + 3000, 8 * S - 400), rms(l, 8 * S + 400, 12 * S));
         CHECK(fabs((double)crossings(l, 8 * S + 2000, 12 * S + 2000) / c4 - 1) < 0.05, "the pitchless trig's pitch: %d crossings", crossings(l, 8 * S + 2000, 12 * S + 2000));
         /* a trigless step's pitch: the note goes on, at the new pitch */
         pt = (Pattern){1 << 0, .amp = 1 << 0, .none = 1 << 8, .note = {{0, 60}, {8, 72}}, .nnote = 2};
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         CHECK(rms(l, 8 * S - 2000, 8 * S + 2000) > 1e-3 && fabs((double)crossings(l, 8 * S + 2000, 12 * S + 2000) / c5 - 1) < 0.05, "a trigless step's pitch: %d crossings", crossings(l, 8 * S + 2000, 12 * S + 2000));
         /* without the trigless bit its pitch does nothing */
         pt.none = 0;
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         CHECK(fabs((double)crossings(l, 8 * S + 2000, 12 * S + 2000) / c4 - 1) < 0.05, "a pitch on a step with no trig: %d crossings", crossings(l, 8 * S + 2000, 12 * S + 2000));
         /* stop ends the sequencer's note */
         pt = (Pattern){1 << 0, .amp = 1 << 0, .note = {{0, 60}}, .nnote = 1};
         pt.stop_at = 4 * S;
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         CHECK(rms(l, 400, 4 * S - 400) > 1e-3 && rms(l, 4 * S + 3000, N) < 1e-5, "stop: %g", rms(l, 4 * S + 3000, N));
         /* NOTE OFF with no note of the sequencer's held: the AMP's release, here of a pitchless trig's sound */
         pt = (Pattern){1 << 0, .amp = 1 << 0, .off = 1 << 4};
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         CHECK(rms(l, 400, 4 * S - 400) > 1e-3 && rms(l, 4 * S + 3000, 8 * S) < 1e-5, "a release with no note held: %g", rms(l, 4 * S + 3000, 8 * S));
         /* in POLY a note's note-off comes before the next note: one voice sounds, as in mono */
         {
            Set poly1[4] = {{AMP + 2, 127}, {AMP + 3, 0}, {LEVEL, 100}, {POLY, 1}};
            pt = (Pattern){1 << 0 | 1 << 8, .amp = 1 << 0 | 1 << 8, .note = {{0, 60}, {8, 67}}, .nnote = 2};
            schedule(2, poly1, 4, NULL, 0, &pt, l, r, N);
            schedule(2, poly1, 4, NULL, 0, &(Pattern){1 << 8, .amp = 1 << 8, .note = {{8, 67}}, .nnote = 1}, base_l, base_r, N);
            CHECK(rms(l, 8 * S + 3000, 12 * S) < 1.15 * rms(base_l, 8 * S + 3000, 12 * S), "POLY: the first note went on: %g against %g", rms(l, 8 * S + 3000, 12 * S), rms(base_l, 8 * S + 3000, 12 * S));
         }
         /* a chord: three voices in POLY, one note alone otherwise */
         Set poly[4] = {{AMP + 2, 127}, {AMP + 3, 0}, {LEVEL, 100}, {POLY, 1}};
         pt = (Pattern){1 << 0, .amp = 1 << 0, .note = {{0, 60}}, .nnote = 1};
         schedule(2, poly, 4, NULL, 0, &pt, base_l, base_r, N);
         pt.chord[0] = (StepNote){0, 64}; pt.chord[1] = (StepNote){0, 67}; pt.nchord = 2;
         schedule(2, poly, 4, NULL, 0, &pt, l, r, N);
         CHECK(rms(l, 2000, 4 * S) > 1.4 * rms(base_l, 2000, 4 * S), "a chord in POLY: %g against %g", rms(l, 2000, 4 * S), rms(base_l, 2000, 4 * S));
         schedule(2, n, 3, NULL, 0, &pt, l, r, N);
         schedule(2, n, 3, NULL, 0, &(Pattern){1 << 0, .amp = 1 << 0, .note = {{0, 60}}, .nnote = 1}, base_l, base_r, N);
         CHECK(diff(l, base_l, 0, N) < 1e-7, "a chord out of POLY plays its note alone");
      }
      /* a trig of a state before version 11 is FILT and LFO: no AMP, so an earlier lock goes on (MIDI notes still end it) */
      pt = (Pattern){1 << 0 | 1 << 8, {{0, AMP + 5, 0}}, 1};
      schedule(2, hold, 3, key, 1, &pt, l, r, N);
      CHECK(rms(l, 400, N) < 1e-6, "an old trig ended a lock: %g", rms(l, 400, N));

      /* a MIDI note ends a lock, unless the switch is off */
      {
         const Sched two[2] = {{100, 48, 1}, {6 * S, 55, 1}};
         pt = (Pattern){0, {{4, AMP + 5, 0}}, 1};
         schedule(2, hold, 3, two, 2, &pt, l, r, N);
         CHECK(rms(l, 4 * S + 800, 6 * S - 200) < 1e-5, "locked until the note");
         CHECK(rms(l, 6 * S + 800, 8 * S) > 1e-3, "a MIDI note must end the lock");
         Set off[4] = {{AMP + 2, 127}, {AMP + 3, 10}, {LEVEL, 100}, {LOCK_END, 0}};
         schedule(2, off, 4, two, 2, &pt, l, r, N);
         CHECK(rms(l, 6 * S + 800, N) < 1e-5, "NOTE ENDS off: the lock must hold (%g)", rms(l, 6 * S + 800, N));
      }
      /* a note on a locked step keeps that step's lock, even a sample ahead of the step */
      for (int early = 0; early <= 1; ++early) {
         const int at = (int)ceil(4 * 5512.5) - early;
         const Sched on[2] = {{100, 48, 1}, {at, 55, 1}};
         pt = (Pattern){0, {{4, AMP + 5, 0}}, 1};
         schedule(2, hold, 3, on, 2, &pt, l, r, N);
         CHECK(rms(l, at + 800, 6 * S) < 1e-5, "a note on its own locked step, %d early: %g", early, rms(l, at + 800, 6 * S));
      }

      /* a note a sample ahead of the next step still ends the previous step's lock */
      {
         const Sched on[2] = {{100, 48, 1}, {(int)ceil(4 * 5512.5) - 1, 55, 1}};
         pt = (Pattern){0, {{3, AMP + 5, 0}}, 1};
         schedule(2, hold, 3, on, 2, &pt, l, r, N);
         CHECK(rms(l, 4 * S + 800, 6 * S) > 1e-3, "a note just ahead of its step must end the last step's lock");
      }

      /* a host position that rounds backward over a step boundary does not play the last step again */
      {
         const int step = 5376;                     /* whole blocks, so the wobble lands on the boundary */
         const double bpm = 44100.0 * 15.0 / step;
         /* step 5 starts on an odd block: the block before runs 8 samples ahead, this one 8 behind */
         const Sched on[2] = {{100, 48, 1}, {5 * step - 1, 55, 1}};
         pt = (Pattern){0, {{4, AMP + 5, 0}}, 1};
         pt.bpm = bpm;
         pt.wobble = 8;
         schedule(2, hold, 3, on, 2, &pt, l, r, N);
         CHECK(rms(l, 4 * step + 800, 5 * step - 200) < 1e-5, "the lock before the note");
         CHECK(rms(l, 5 * step + 800, 7 * step) > 1e-3, "a step played twice: its lock came back after the note ended it");
      }

      /* an LFO-page lock reaches the LFO: lock its depth on the first step */
      {
         Set wob[8] = {{AMP + 2, 127}, {FILT + 1, 50}, {LFO, 3}, {LFO + 1, 1}, {LFO + 3, 0}, {LFO + 4, 3}, {LFO + 5, 64}, {LFO + 7, 0}};
         pt = (Pattern){1};
         schedule(2, wob, 8, key, 1, &pt, base_l, base_r, N);
         pt = (Pattern){1, {{0, LFO + 7, 90}}, 1};
         schedule(2, wob, 8, key, 1, &pt, l, r, N);
         CHECK(wobble(l, 8000, N) > 3 * wobble(base_l, 8000, N), "a lock on LFO DPTH");
      }

      /* stop: locks return to the kit, and a held MIDI note keeps sounding */
      pt = (Pattern){1, {{0, AMP + 5, 20}}, 1};
      pt.stop_at = 3 * S;
      schedule(2, hold, 3, key, 1, &pt, l, r, N);
      CHECK(rms(l, 800, 3 * S - 200) > 1e-4, "sounds before stop");
      CHECK(rms(l, 3 * S + 800, N) > 2 * rms(l, 800, 3 * S - 200), "stop must return VOL to the kit and keep the note");

      /* 64 steps: from beat 9.75 the playhead is on step 39, so a lock on step 40 plays a step later;
       * at the default 16 steps that step is past the end and never plays */
      for (int len = 16; len <= 64; len += 48) {
         pt = (Pattern){0, {{40, AMP + 5, 0}}, 1};
         pt.length = len;
         pt.start = 39 / 4.0;
         schedule(2, hold, 3, key, 1, &pt, l, r, N);
         if (len == 64) CHECK(rms(l, S + 800, N) < 1e-5, "step 40 of 64: %g", rms(l, S + 800, N));
         else CHECK(rms(l, S + 800, N) > 1e-3, "step 40 of 16 must not play");
      }
      /* a short length wraps: six steps, the lock on step 0 comes back at the seventh sixteenth */
      for (int len = 6; len <= 16; len += 10) {
         pt = (Pattern){1 | 1 << 4, {{0, AMP + 5, 0}}, 1, .amp = 1 | 1 << 4};
         pt.length = len;
         schedule(2, hold, 3, key, 1, &pt, l, r, N);
         CHECK(rms(l, 4 * S + 800, 6 * S - 200) > 1e-3, "kit VOL after the AMP trig on step 4");
         if (len == 6) CHECK(rms(l, 6 * S + 800, 10 * S - 200) < 1e-5, "length 6 wraps to the lock: %g", rms(l, 6 * S + 800, 10 * S - 200));
         else CHECK(rms(l, 6 * S + 800, 10 * S - 200) > 1e-3, "length 16 does not wrap yet");
      }
      /* the speeds: 6, 3, 8 or 4 MIDI clocks a step. A lock on step k plays k * clocks / 6 sixteenths in. */
      {
         const int clocks[4] = {6, 3, 8, 4}, k[4] = {8, 8, 6, 12};
         for (int sp = 0; sp < 4; ++sp) {
            const int t = (int)ceil(k[sp] * clocks[sp] / 6.0 * 5512.5);
            pt = (Pattern){0, {{k[sp], AMP + 5, 0}}, 1};
            pt.speed = sp;
            schedule(2, hold, 3, key, 1, &pt, l, r, N);
            CHECK(rms(l, t - 2 * S + 400, t - 400) > 1e-3, "speed %d: before step %d", sp, k[sp]);
            CHECK(rms(l, t + 800, t + 2 * S) < 1e-5, "speed %d: step %d at %d", sp, k[sp], t);
         }
      }
      /* a start in the middle of the song: at beat 6 a 12-step pattern is on its step 0, a 16-step one on step 8 */
      for (int len = 12; len <= 16; len += 4) {
         pt = (Pattern){0, {{2, AMP + 5, 0}}, 1};
         pt.length = len;
         pt.start = 6;
         schedule(2, hold, 3, key, 1, &pt, l, r, N);
         if (len == 12) CHECK(rms(l, 2 * S + 800, 4 * S) < 1e-5, "12 steps from beat 6: step 2 at the third sixteenth");
         else CHECK(rms(l, 2 * S + 800, 4 * S) > 1e-3 && rms(l, 10 * S + 800, 12 * S) < 1e-5, "16 steps from beat 6: step 2 at the eleventh");
      }

      /* POLY: locks reach every voice (the chord's VOL goes to 0) */
      {
         Set p2[4] = {{AMP + 2, 127}, {AMP + 3, 10}, {POLY, 1}, {LEVEL, 100}};
         const Sched chord[2] = {{100, 48, 1}, {100, 60, 1}};
         pt = (Pattern){0, {{2, AMP + 5, 0}}, 1};
         schedule(2, p2, 4, chord, 2, &pt, l, r, N);
         CHECK(rms(l, 800, 2 * S - 200) > 1e-3, "chord before the lock");
         CHECK(rms(l, 2 * S + 1000, 4 * S) < 1e-5, "a lock must reach all voices: %g", rms(l, 2 * S + 1000, 4 * S));
      }
   }

   /* patterns. A01 is silent: its step 0 locks VOL to 0 until the next trig, which is its step 0 again. B01 is loud: a
    * trig on every step, no locks. A bar is 16 steps of S frames. */
   {
      const int S = 5513, B = 88200;
      static float pl[4 * N];
      Set hold[3] = {{AMP + 2, 127}, {AMP + 3, 10}, {LEVEL, 100}};
      const Pat ab[2] = {{0, 1, 16, 0, {{0, AMP + 5, 0}}, 1}, {16, 0xffff, 16, 0, {{0}}, 0}};
      #define LOUD(a, b) (rms(pl, a, b) > 1e-3)
      #define QUIET(a, b) (rms(pl, a, b) < 1e-5)
      /* a change waits for the pattern's end; asked back, it does not happen */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{4 * S, BANK, 1}}, 1, 0, 0, 0, 0}, pl, 2 * B);
      CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "B01 at the end of A01: %g %g", rms(pl, 800, B - 200), rms(pl, B + 800, 2 * B));
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{4 * S, BANK, 1}, {8 * S, BANK, 0}}, 2, 0, 0, 0, 0}, pl, 2 * B);
      CHECK(QUIET(800, 2 * B), "B01 asked for and taken back");
      /* on its last step it is too late: the step counter has passed the end a MIDI clock before the next bar */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{B - 256, BANK, 1}}, 1, 0, 0, 0, 0}, pl, 3 * B);
      CHECK(QUIET(800, 2 * B - 200) && LOUD(2 * B + 800, 3 * B), "B01 asked for in A01's last clock: a bar later");
      /* at once: B01 from its next trig, placed where it would be had it played from the song's start; in a step's first
       * MIDI clock (919 frames) that step plays, as at a jump, after it the next */
      play(hold, 3, &(Song){ab, 2, 0, 1, (Move[]){{4 * S + 1000, BANK, 1}}, 1, 0, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 5 * S - 200) && LOUD(5 * S + 800, B), "AT ONCE: %g %g", rms(pl, 800, 5 * S - 200), rms(pl, 5 * S + 800, B));
      /* at once on a step's first sample: that step is B01's */
      play(hold, 3, &(Song){ab, 2, 0, 1, (Move[]){{22050, BANK, 1}}, 1, 0, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 22050 - 200) && LOUD(22050 + 800, B), "AT ONCE on step 4's first sample");
      play(hold, 3, &(Song){ab, 2, 0, 1, (Move[]){{4 * S + 900, BANK, 1}}, 1, 0, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 4 * S - 200) && LOUD(4 * S + 1700, B), "AT ONCE in step 4's first clock");
      /* AT ONCE turned on while a change waits; in step 6's first clock, step 6 is B01's */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{2 * S, BANK, 1}, {6 * S + 1000, PAT_NOW, 1}}, 2, 0, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 7 * S - 200) && LOUD(7 * S + 800, B), "AT ONCE turned on");
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{2 * S, BANK, 1}, {33980, PAT_NOW, 1}}, 2, 0, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 33980 - 200) && LOUD(33980 + 800, 7 * S - 200), "AT ONCE turned on in step 6's first clock");
      /* at once to a pattern of another length: placed by the song's start, B01 of 12 steps is on its step 8 at step 20 */
      {
         const Pat twelve[2] = {ab[0], {16, 1 << 9, 12, 0, {{0}}, 0}};
         play(hold, 3, &(Song){twelve, 2, 0, 1, (Move[]){{B + 4 * S + 1000, BANK, 1}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(B + 800, B + 5 * S - 200) && LOUD(B + 5 * S + 800, B + 9 * S - 200), "AT ONCE placed B01 at its step 8: %g",
               rms(pl, B + 5 * S + 800, B + 9 * S - 200));
      }
      /* modulated: at the end, or at once */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{4 * S, -1, 1}}, 1, 0, 0, 0, 0}, pl, 2 * B);
      CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "modulated to B01");
      play(hold, 3, &(Song){ab, 2, 0, 1, (Move[]){{4 * S + 1000, -1, 1}}, 1, 0, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 5 * S - 200) && LOUD(5 * S + 800, B), "modulated to B01 at once");
      /* NUMBER within the bank, and with BANK; each modulated, and both from a state; a NUMBER change of a step's first
       * sample at once, as BANK's: A03 is loud, as is C05 */
      {
         const Pat more[4] = {ab[0], {2, 0xffff, 16, 0, {{0}}, 0}, ab[1], {36, 0xffff, 16, 0, {{0}}, 0}};   /* in order, as a state lists them */
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{4 * S, NUMBER, 2}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "A03 at the end of A01");
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{4 * S, BANK, 2}, {8 * S, NUMBER, 4}}, 2, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "C05 by BANK, then NUMBER");
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{4 * S, BANK, 2}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(800, 2 * B), "C01, which is empty");
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{4 * S, -2, 2}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "NUMBER modulated to A03");
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{4 * S, -1, 2}, {4 * S, -2, 4}}, 2, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "both modulated to C05");
         play(hold, 3, &(Song){more, 4, 36, 0, NULL, 0, 0, 0, 0, 0}, pl, B);
         CHECK(LOUD(800, B), "a state's C05");
         play(hold, 3, &(Song){more, 4, 0, 1, (Move[]){{22050, NUMBER, 2}}, 1, 0, 0, 0, 0}, pl, B);
         CHECK(QUIET(800, 22050 - 200) && LOUD(22050 + 800, B), "NUMBER at NOW on step 4's first sample");
         /* in the block of the end's last MIDI clock (87040-87295; the counter passes the end at 87281), before it: in time */
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{87100, NUMBER, 2}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(800, B - 200) && LOUD(B + 800, 2 * B), "A03 asked for in the block of A01's end");
         play(hold, 3, &(Song){more, 4, 0, 0, (Move[]){{0, NUMBER, 2}}, 1, 0, 0, 0, 0}, pl, B);
         CHECK(LOUD(800, B), "A03 set as the transport starts");
      }
      /* BANK on the first sample a start plays, as a host sends automation at a start */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{0, BANK, 1}}, 1, 0, 0, 0, 0}, pl, B);
      CHECK(LOUD(800, B), "B01 set as the transport starts");
      /* stopped, a state's pattern plays from the start */
      play(hold, 3, &(Song){ab, 2, 16, 0, NULL, 0, 0, 0, 0, 0}, pl, B);
      CHECK(LOUD(800, B), "a state's B01");
      /* a jump takes it at once: back to beat 0 from step 8 */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{4 * S, BANK, 1}}, 1, 44032, 0, 0, 0}, pl, B);
      CHECK(QUIET(800, 44032 - 200) && LOUD(44032 + 800, B), "a jump plays B01");
      /* so does a stop: on restart B01 plays on at its place */
      play(hold, 3, &(Song){ab, 2, 0, 0, (Move[]){{4 * S, BANK, 1}}, 1, 0, 0, 33024, 44032}, pl, 2 * B);
      CHECK(LOUD(44032 + 800, B - 200) && LOUD(B + 800, 2 * B), "B01 after a stop");
      /* the next pattern's speed from its first step: at 3/4X, step 1 eight MIDI clocks after it (the counter has the old 1X
       * on the clock it wraps; were step 0 timed at 1X, it would run again and step 1 late) */
      {
         const Pat slow[2] = {ab[0], {16, 3, 4, 2, {{0, AMP + 5, 0}}, 1}};
         play(hold, 3, &(Song){slow, 2, 0, 0, (Move[]){{4 * S, BANK, 1}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         CHECK(QUIET(B + 600, B + 7350 - 200) && LOUD(B + 7350 + 800, B + 12000), "3/4X: step 1 eight clocks after step 0: %g",
               rms(pl, B + 7350 + 800, B + 12000));
      }
      /* the next pattern's length and speed at the wrap: B01 is four steps, silent for two, loud for two */
      for (int sp = 0; sp < 2; ++sp) {
         const Pat four[2] = {ab[0], {16, 1 | 1 << 2, 4, sp, {{0, AMP + 5, 0}}, 1}};
         const int T = sp ? S / 2 : S;   /* 2X: half a step */
         play(hold, 3, &(Song){four, 2, 0, 0, (Move[]){{4 * S, BANK, 1}}, 1, 0, 0, 0, 0}, pl, 2 * B);
         for (int k = 0; k < 6; k += 2) {
            const int a = B + 2 * k * T;
            CHECK(QUIET(a + 600, a + 2 * T - 200) && LOUD(a + 2 * T + 600, a + 4 * T - 200), "speed %d: four steps, part %d: %g %g", sp, k,
                  rms(pl, a + 600, a + 2 * T - 200), rms(pl, a + 2 * T + 600, a + 4 * T - 200));
         }
      }
      #undef LOUD
      #undef QUIET

      /* PATTERN BANK's, NUMBER's and CHANGE's texts */
      const clap_plugin_t *p = create(2);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      clap_param_info_t info;
      CHECK(pa->get_info(p, BANK, &info) && !strcmp(info.name, "PATTERN BANK") && !strcmp(info.module, "PATTERN") && info.max_value == 7
            && (info.flags & CLAP_PARAM_IS_STEPPED) && (info.flags & CLAP_PARAM_IS_MODULATABLE) && (info.flags & CLAP_PARAM_IS_AUTOMATABLE), "BANK's info");
      CHECK(pa->get_info(p, NUMBER, &info) && !strcmp(info.name, "PATTERN NUMBER") && !strcmp(info.module, "PATTERN") && info.max_value == 15
            && info.default_value == 0 && (info.flags & CLAP_PARAM_IS_STEPPED) && (info.flags & CLAP_PARAM_IS_MODULATABLE), "NUMBER's info");
      CHECK(pa->get_info(p, PAT_NOW, &info) && !strcmp(info.name, "PATTERN CHANGE") && info.max_value == 1 && info.default_value == 0
            && !(info.flags & CLAP_PARAM_IS_MODULATABLE), "PATTERN CHANGE's info");
      char t[CLAP_NAME_SIZE];
      static const struct { int id, v; const char *t; } names[] = {{BANK, 0, "A"}, {BANK, 1, "B"}, {BANK, 7, "H"}, {NUMBER, 0, "1"}, {NUMBER, 4, "5"},
                                                                   {NUMBER, 15, "16"}, {PAT_NOW, 0, "AT END"}, {PAT_NOW, 1, "NOW"}};
      for (int i = 0; i < 8; ++i) CHECK(pa->value_to_text(p, (clap_id)names[i].id, names[i].v, t, sizeof t) && !strcmp(t, names[i].t), "%d reads %s", names[i].v, t);
      static const struct { int id; const char *t; int v; } typed[] = {{BANK, "b", 1}, {BANK, "H", 7}, {BANK, "a", 0}, {BANK, "I", -1}, {BANK, "A1", -1},
         {BANK, "", -1}, {BANK, "1", -1}, {NUMBER, "1", 0}, {NUMBER, "16", 15}, {NUMBER, "05", 4}, {NUMBER, "0", -1}, {NUMBER, "17", -1},
         {NUMBER, "A1", -1}, {NUMBER, "", -1}, {NUMBER, "3x", -1}, {PAT_NOW, "at end", 0}, {PAT_NOW, "NOW", 1}, {PAT_NOW, "on", 1}, {PAT_NOW, "off", 0},
         {PAT_NOW, "later", -1}};
      for (int i = 0; i < 20; ++i) {
         double x = -1;
         const bool ok = pa->text_to_value(p, (clap_id)typed[i].id, typed[i].t, &x);
         CHECK(typed[i].v < 0 ? !ok : ok && x == typed[i].v, "'%s' reads %g", typed[i].t, ok ? x : -1);
      }

      /* version 10: a round trip; only A01 and the three left alone saves in the oldest version that holds it; version 9's
       * PATTERN comes back as BANK and NUMBER; bad ones refused */
      const clap_plugin_state_t *sq = p->get_extension(p, CLAP_EXT_STATE);
      Buffer in = state(p, 10, 16, 1, ab, 2), out = {{0}, 0, 0}, want;
      clap_istream_t is = {&in, buf_read};
      clap_ostream_t os = {&out, buf_write};
      CHECK(sq->load(p, &is) && sq->save(p, &os) && out.size == in.size && !memcmp(out.data, in.data, in.size), "version 10 round trip: %d of %d bytes", (int)out.size, (int)in.size);
      in = state(p, 10, 0, 0, ab, 1); in.pos = 0; out.size = 0;
      CHECK(sq->load(p, &is) && sq->save(p, &os) && out.size == STATE_SIZE && out.data[7] == 6 && out.data[PAT] == 1, "A01 alone saves as version 6");
      in = state(p, 10, 0, 0, ab, 2); in.pos = 0; out.size = 0;
      CHECK(sq->load(p, &is) && sq->save(p, &os) && out.size == in.size && !memcmp(out.data, in.data, in.size), "B01 too, on A01: version 10");
      for (int k = 0; k < 3; ++k) {   /* NUMBER, BANK or CHANGE moved alone */
         in = state(p, 10, k == 0 ? 3 : k == 1 ? 16 : 0, k == 2, NULL, 0); in.pos = 0; out.size = 0;
         CHECK(sq->load(p, &is) && sq->save(p, &os) && out.data[7] == 10 && out.size == 8 + 8 * NPARAM + 4 && !memcmp(out.data, in.data, in.size),
               "%s moved alone: version 10, %d bytes", k == 0 ? "NUMBER" : k == 1 ? "BANK" : "CHANGE", (int)out.size);
      }
      /* what makes a pattern one to save: trigs, a length, a speed, a lock; H16 last */
      const Pat six[6] = {ab[0], ab[1], {32, 0, 12, 0, {{0}}, 0}, {64, 0, 16, 1, {{0}}, 0}, {100, 0, 16, 0, {{5, AMP + 5, 3}}, 1}, {127, 2, 64, 3, {{63, LFO, 8}}, 1}};
      in = state(p, 10, 127, 0, six, 6); in.pos = 0; out.size = 0;
      CHECK(sq->load(p, &is) && sq->save(p, &os) && out.size == in.size && !memcmp(out.data, in.data, in.size), "six patterns, H16 at 64 steps 3/2X");
      for (int k = 0; k < 4; ++k) {   /* version 9's PATTERN: A01, A04, C06, H16 */
         static const int pats[4] = {0, 3, 37, 127};
         in = state(p, 9, pats[k], k & 1, six, 6); in.pos = 0; out.size = 0;
         want = state(p, 10, pats[k], k & 1, six, 6);
         CHECK(sq->load(p, &is) && sq->save(p, &os) && out.size == want.size && !memcmp(out.data, want.data, want.size), "version 9's PATTERN %d as BANK and NUMBER", pats[k]);
      }
      /* the editor's width and the flags: KEYBOARD CAPTURE kept off, and an effect's note 0; in version 9 too */
      for (int fx = 0; fx < 2; ++fx) {
         const clap_plugin_t *e = fx ? create(FX0 + 1) : p;
         const clap_plugin_state_t *se = e->get_extension(e, CLAP_EXT_STATE);
         for (int flags = 0; flags < (fx ? 4 : 2); ++flags)
            for (int version = 9; version <= 10; ++version) {
               in = state(e, version, 16, 0, ab, 2); in.pos = 0; out.size = 0;
               want = state(e, 10, 16, 0, ab, 2);
               const int h = 8 + 8 * (version == 9 ? V9PARAM : NPARAM), w = 8 + 8 * NPARAM;
               in.data[h] = 0xae; in.data[h + 1] = 0x06; in.data[h + 2] = (uint8_t)flags;   /* 1710 */
               want.data[w] = 0xae; want.data[w + 1] = 0x06; want.data[w + 2] = (uint8_t)flags;
               CHECK(se->load(e, &is) && se->save(e, &os) && out.size == want.size && !memcmp(out.data, want.data, want.size), "version %d, %s, flags %d", version, fx ? "an effect" : "a synth", flags);
            }
         if (fx) e->destroy(e);
      }
      for (int version = 9; version <= 10; ++version) {
         const int head = 8 + 8 * (version == 9 ? V9PARAM : NPARAM) + 4, second = head + 1 + PAT_BYTES;
         static const struct { int at, v; } bad[] = {{-1, 4}, {-1, 1}, {-1, 129}, {1 + PAT_BYTES, 0}, {1 + PAT_BYTES, 128}, {0, 16}, {9, 1},
                                                      {9, 65}, {10, 4}, {11, 0xfe}, {11 + LFO, 9}, {-2, 4}, {-2, 2}};
         for (int i = 0; i < 13; ++i) {
            in = state(p, version, 0, 0, ab, 2); in.pos = 0;
            in.data[bad[i].at == 1 + PAT_BYTES ? second : head + bad[i].at] = (uint8_t)bad[i].v;
            CHECK(!sq->load(p, &is), "bad version %d state %d", version, i);
         }
         in = state(p, version, 0, 0, ab, 2); in.pos = 0; in.size -= 1;
         CHECK(!sq->load(p, &is), "a short version %d state", version);
         in = state(p, version, 0, 0, ab, 2); in.pos = 0; in.size += 1;
         CHECK(!sq->load(p, &is), "a long version %d state", version);
      }
      for (int k = 0; k < 4; ++k) {   /* out of range: BANK 8, NUMBER 16, version 9's PATTERN 128, version 10's BANK as a pattern */
         static const struct { int version, id; double v; } far[4] = {{10, BANK, 8}, {10, NUMBER, 16}, {9, BANK, 128}, {10, BANK, 16}};
         in = state(p, far[k].version, 0, 0, ab, 2); in.pos = 0;
         memcpy(in.data + 8 + 8 * far[k].id, &far[k].v, 8);
         CHECK(!sq->load(p, &is), "version %d, parameter %d at %g", far[k].version, far[k].id, far[k].v);
      }
      /* version 11: AMP, NOTE OFF, trigless, pitches and chords round trip; a pitch or chord note over 127 but 255 (none) is refused */
      {
         const Pattern np = {1 << 3, .amp = 1 << 0 | 1 << 8, .off = 1 << 12, .none = 1 << 5, .note = {{0, 60}, {5, 64}, {8, 72}}, .nnote = 3,
                             .chord = {{0, 64}, {0, 67}}, .nchord = 2, .length = 24, .speed = 2, .lock = {{8, AMP + 5, 9}}, .nlock = 1};
         in = v11(p, &np); in.pos = 0; out.size = 0;
         CHECK(in.data[7] == 11 && sq->load(p, &is) && sq->save(p, &os) && out.size == in.size && !memcmp(out.data, in.data, in.size), "version 11 round trip: %d of %d bytes", (int)out.size, (int)in.size);
         const Pattern pitched = {1 << 3, .note = {{3, 50}}, .nnote = 1};   /* old trigs, but a pitch: still version 11 */
         in = v11(p, &pitched); in.pos = 0; out.size = 0;
         CHECK(sq->load(p, &is) && sq->save(p, &os) && out.size == in.size && !memcmp(out.data, in.data, in.size), "old trigs with a pitch: %d of %d bytes", (int)out.size, (int)in.size);
         const int at = 8 + 8 * NPARAM + 5;   /* A01's bytes */
         static const struct { int off, v; } bad[] = {{42 + 1, 128}, {42 + 7, 254}, {42 + 64 + 3, 200}, {40, 1}, {41, 4}, {42 + 64 * 6 + 3, 0x80}};
         for (int i = 0; i < 6; ++i) {
            in = v11(p, &np); in.pos = 0;
            in.data[at + bad[i].off] = (uint8_t)bad[i].v;
            CHECK(!sq->load(p, &is), "bad version 11 state %d", i);
         }
      }
      p->destroy(p);
   }

   /* the FX machines */
   {
      static float sl[N], sr[N], xl[N], xr[N];
      for (int i = 0; i < N; ++i) {   /* a chord of two tones as the input, a 1 kHz tone as the sidechain */
         sl[i] = (float)(0.3 * sin(2 * M_PI * 220 * i / 44100.0) + 0.2 * sin(2 * M_PI * 331 * i / 44100.0));
         sr[i] = (float)(0.3 * sin(2 * M_PI * 277 * i / 44100.0));
         xl[i] = xr[i] = (float)(0.5 * sin(2 * M_PI * 1000 * i / 44100.0));
      }
      for (int m = 0; m < MACHINES; ++m) {
         const clap_plugin_t *p = create(m);
         const clap_plugin_audio_ports_t *ap = p->get_extension(p, CLAP_EXT_AUDIO_PORTS);
         const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
         const clap_plugin_latency_t *lat = p->get_extension(p, CLAP_EXT_LATENCY);
         const uint32_t ins = !IS_FX(m) ? 0 : m == FX0 + 4 ? 2 : 1;
         CHECK(ap->count(p, true) == ins && ap->count(p, false) == 1, "machine %d ports", m);
         for (uint32_t i = 0; i < ins; ++i) {
            clap_audio_port_info_t info;
            CHECK(ap->get(p, i, true, &info) && info.id == i && info.channel_count == 2 && !!(info.flags & CLAP_AUDIO_PORT_IS_MAIN) == !i, "machine %d input %u", m, i);
         }
         const clap_plugin_descriptor_t *d = factory->get_plugin_descriptor(factory, (uint32_t)m);
         CHECK(!strcmp(d->features[0], !IS_FX(m) ? CLAP_PLUGIN_FEATURE_INSTRUMENT : CLAP_PLUGIN_FEATURE_AUDIO_EFFECT), "machine %d features", m);
         clap_param_info_t info;
         CHECK(pa->get_info(p, AMP + 2, &info) && info.default_value == (!IS_FX(m) ? 64 : 127), "machine %d DEC default", m);
         for (int k = LPKEY; k <= HPKEY; ++k) {   /* as a cleared kit has them, whatever the machine */
            double v = -1;
            CHECK(pa->get_info(p, (uint32_t)k, &info) && info.default_value == 1 && pa->get_value(p, (clap_id)k, &v) && v == 1, "machine %d key tracking %d: %g", m, k, v);
         }
         p->activate(p, 44100, 1, 512); CHECK(lat->get(p) == (!IS_FX(m) ? 0u : 16u), "machine %d latency %u", m, lat->get(p)); p->deactivate(p);
         p->activate(p, 48000, 1, 512); CHECK(lat->get(p) > (!IS_FX(m) ? 0u : 16u) && lat->get(p) < 250, "machine %d latency at 48: %u", m, lat->get(p)); p->deactivate(p);
         p->destroy(p);
      }
      in_l = sl; in_r = sr;
      for (int m = FX0; m < FX1; ++m)
         for (int rt = 0; rt < 2; ++rt) {   /* the input passes with no note, from the start, and stays */
            render(m, NULL, 0, -1, 0, rt ? 48000 : 44100, l, r, N);
            CHECK(rms(l, 30000, N) > 0.01 && rms(r, 30000, N) > 0.01, "machine %d rate %d: %g %g", m, rt, rms(l, 30000, N), rms(r, 30000, N));
            CHECK(rms(l, 12000, 20000) > 0.5 * rms(l, N - 8000, N), "machine %d rate %d: late", m, rt);
            const Set mute[1] = {{SYN + 7, 0}};
            render(m, mute, 1, -1, 0, rt ? 48000 : 44100, l, r, N);
            CHECK(rms(l, 30000, N) < 1e-4, "machine %d rate %d: INP 0 lets through %g", m, rt, rms(l, 30000, N));
         }
      {   /* THRU: one block late at 44.1 kHz; with DEC and REL down the AMP closes, and a note reopens it */
         render(FX0, NULL, 0, -1, 0, 44100, l, r, N);
         CHECK(rms(l, 0, 16) == 0 && rms(l, 16, 32) > 0, "THRU: the first block is silence");
         const Set shut[2] = {{AMP + 2, 20}, {AMP + 3, 20}};
         const Sched note[2] = {{44100, 60, 1}, {46100, 60, 0}};
         schedule(FX0, shut, 2, note, 2, NULL, l, r, N);
         CHECK(rms(l, 40000, 44100) < 1e-4, "THRU: the envelope does not close: %g", rms(l, 40000, 44100));
         CHECK(rms(l, 44300, 46000) > 0.01, "THRU: the note does not open it: %g", rms(l, 44300, 46000));
      }
      {   /* RINGMOD: with EXT and MIX up, the sidechain is the carrier */
         const Set ext[2] = {{SYN + 1, 127}, {SYN + 3, 127}};
         render(FX0 + 4, ext, 2, -1, 0, 44100, l, r, N);
         CHECK(rms(l, 30000, N) < 1e-3, "RINGMOD: no sidechain, no carrier: %g", rms(l, 30000, N));
         ext_l = xl; ext_r = xr;
         render(FX0 + 4, ext, 2, -1, 0, 44100, l, r, N);
         CHECK(rms(l, 30000, N) > 0.01, "RINGMOD: the sidechain does not carry: %g", rms(l, 30000, N));
         render(FX0 + 4, ext, 2, -1, 0, 48000, l, r, N);
         CHECK(rms(l, 30000, N) > 0.01, "RINGMOD: the sidechain at 48 kHz: %g", rms(l, 30000, N));
         ext_l = ext_r = NULL;
      }
      {   /* POLY on an effect: each voice is a whole FX track, all on the same input */
         const Set poly[1] = {{POLY, 1}};
         const Sched chord[2] = {{100, 48, 1}, {100, 60, 1}};
         schedule(FX0 + 4, poly, 1, chord, 2, NULL, l, r, N);
         CHECK(rms(l, 30000, N) > 0.01, "POLY RINGMOD: %g", rms(l, 30000, N));
      }
      in_l = in_r = NULL;
      /* key tracking is on, and changes nothing until the first note: a new effect starts on note 0. One of a state saved before
       * 0.15.0 starts on C4 and is saved as it came */
      for (int m = FX0; m < FX1; ++m) {
         enum { NEW, OFF, OLD, OLD_AGAIN, OLD_OFF, KINDS };
         double low[KINDS], played[KINDS];
         Buffer old = {{0}, 0, 0};
         for (int k = 0; k < KINDS; ++k) {
            const clap_plugin_t *p = create(m);
            const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
            Buffer b = {{0}, 0, 0}, saved = {{0}, 0, 0};
            clap_ostream_t os = {&b, buf_write}, so = {&saved, buf_write};
            clap_istream_t is = {&b, buf_read}, io = {&old, buf_read};
            set_params(p, (Set[]){{SYN + 3, 0}, {SYN + 7, 64}}, 2);   /* MIX 0: the dry sound */
            if (k == OFF || k == OLD_OFF) set_params(p, (Set[]){{LPKEY, 0}, {HPKEY, 0}}, 2);
            CHECK(st->save(p, &os) && b.size == STATE_SIZE && b.data[7] == 7, "machine %d saves version %d", m, b.data[7]);
            if (k == OLD || k == OLD_OFF) b.data[7] = 6;
            if (k == OLD_AGAIN) CHECK(old.data[7] == 6 && st->load(p, &io), "machine %d: what an old one saves", m);
            else CHECK(st->load(p, &is), "machine %d kind %d load", m, k);
            CHECK(st->save(p, &so) && saved.data[7] == (k == NEW || k == OFF ? 7 : 6) && (k == OLD_AGAIN || !memcmp(saved.data, b.data, STATE_SIZE)), "machine %d kind %d saves %d", m, k, saved.data[7]);
            if (k == OLD) old = saved, old.pos = 0;
            CHECK(p->activate(p, 44100, 1, 512) && p->start_processing(p), "activate");
            tone(p, 50, -1);
            low[k] = tone(p, 50, -1);
            played[k] = tone(p, 50, 60);
            if (k == NEW) {   /* the last note stays; a reset forgets it */
               CHECK(fabs(tone(p, 50, -1) - played[k]) < 0.3, "machine %d: the note is forgotten", m);
               p->reset(p);
               tone(p, 50, -1);
               CHECK(fabs(tone(p, 50, -1) - low[k]) < 0.1, "machine %d: reset", m);
            }
            p->stop_processing(p); p->deactivate(p); p->destroy(p);
         }
         CHECK(fabs(low[NEW] - low[OFF]) < 0.1, "machine %d: a new one's 50 Hz is %g dB, without tracking %g", m, low[NEW], low[OFF]);
         CHECK(fabs(played[OFF] - low[OFF]) < 0.1 && fabs(played[OLD_OFF] - low[OFF]) < 0.1 && fabs(low[OLD_OFF] - low[OFF]) < 0.1, "machine %d: tracking off: %g, %g, %g, %g", m, low[OFF], played[OFF], low[OLD_OFF], played[OLD_OFF]);
         CHECK(fabs(played[NEW] - low[NEW] + 16.1) < 0.3, "machine %d: after C4 50 Hz is %g dB, was %g", m, played[NEW], low[NEW]);
         CHECK(fabs(low[OLD] - played[NEW]) < 0.3 && fabs(played[OLD] - low[OLD]) < 0.3 && fabs(low[OLD_AGAIN] - low[OLD]) < 0.1, "machine %d: an old one %g, %g, again %g", m, low[OLD], played[OLD], low[OLD_AGAIN]);
      }
      {   /* a state loaded while it runs: until the first note its start counts at once, after it the note does */
         const clap_plugin_t *p = create(FX0);
         const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
         Buffer b = {{0}, 0, 0};
         clap_ostream_t os = {&b, buf_write};
         clap_istream_t is = {&b, buf_read};
         CHECK(st->save(p, &os) && p->activate(p, 44100, 1, 512) && p->start_processing(p), "activate");
         double at[5];
         for (int k = 0; k < 5; ++k) {
            if (k == 1 || k == 4) { b.data[7] = k == 1 ? 6 : 7; b.pos = 0; CHECK(st->load(p, &is), "load"); }
            if (k == 2) { b.data[7] = 7; b.pos = 0; CHECK(st->load(p, &is), "load"); }
            tone(p, 50, k == 3 ? 72 : -1);
            at[k] = tone(p, 50, -1);
         }
         CHECK(at[1] < at[0] - 15 && fabs(at[2] - at[0]) < 0.1 && at[3] < at[0] - 30 && fabs(at[4] - at[3]) < 0.3, "loaded while running: %g %g %g %g %g", at[0], at[1], at[2], at[3], at[4]);
         p->stop_processing(p); p->deactivate(p); p->destroy(p);
      }
      {   /* RINGMOD's oscillator follows the same note: 8 Hz, or C4 as it was saved */
         for (int k = 0; k < 2; ++k) {
            const clap_plugin_t *p = create(FX0 + 4);
            const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
            Buffer b = {{0}, 0, 0};
            clap_ostream_t os = {&b, buf_write};
            clap_istream_t is = {&b, buf_read};
            set_params(p, (Set[]){{SYN + 3, 127}, {LPKEY, 0}, {HPKEY, 0}}, 3);
            CHECK(st->save(p, &os), "save");
            if (k) b.data[7] = 6;
            CHECK(st->load(p, &is) && p->activate(p, 44100, 1, 512) && p->start_processing(p), "load");
            tone(p, 0, -1);
            tone(p, 0, -1);   /* a constant times the oscillator */
            const int n = crossings(tone_out, 0, 26460);
            CHECK(k ? abs(n - 157) <= 2 : n >= 4 && n <= 6, "RINGMOD %s: %d cycles in 0.6 s", k ? "as saved" : "new", n);   /* 261.6 Hz, 8.18 Hz */
            p->stop_processing(p); p->deactivate(p); p->destroy(p);
         }
      }
      for (int m = 0; m < FX0; ++m) {   /* an instrument's state is as it was */
         const clap_plugin_t *p = create(m);
         const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
         Buffer b = {{0}, 0, 0};
         clap_ostream_t os = {&b, buf_write};
         clap_istream_t is = {&b, buf_read};
         CHECK(st->save(p, &os) && b.data[7] == 6, "machine %d saves version %d", m, b.data[7]);
         b.data[7] = 7;
         CHECK(!st->load(p, &is), "machine %d takes an effect's version", m);
         p->destroy(p);
         static float first[26460];   /* a new one glides into its first note from C4, as one that was saved */
         for (int k = 0; k < 2; ++k) {
            p = create(m);
            st = p->get_extension(p, CLAP_EXT_STATE);
            set_params(p, (Set[]){{AMP + 7, 100}}, 1);
            b.size = b.pos = 0;
            if (k) CHECK(st->save(p, &os) && st->load(p, &is), "machine %d save and load", m);
            CHECK(p->activate(p, 44100, 1, 512) && p->start_processing(p), "activate");
            tone(p, 50, -1);
            tone(p, 50, 72);
            if (!k) memcpy(first, tone_out, sizeof first);
            else CHECK(!memcmp(first, tone_out, sizeof first) && rms(first, 0, 13230) > 0.001, "machine %d: the first glide of a new one", m);
            p->stop_processing(p); p->deactivate(p); p->destroy(p);
         }
      }
      {
         const clap_plugin_t *p = create(FX0);
         const clap_plugin_state_t *st = p->get_extension(p, CLAP_EXT_STATE);
         Buffer b = {{0}, 0, 0};
         clap_ostream_t os = {&b, buf_write};
         clap_istream_t is = {&b, buf_read};
         CHECK(st->save(p, &os), "save");
         b.data[7] = 8;
         CHECK(!st->load(p, &is), "a version to come");
         p->destroy(p);
      }
      render(FX0 + 1, NULL, 0, 60, 1000, 44100, l, r, N);   /* no input buffer: silence */
      CHECK(rms(l, 0, N) == 0, "REVERB without input: %g", rms(l, 0, N));
   }

   {  /* VO-6: a vowel on a note, a consonant in front of it by CONS, its knobs' names as the unit shows them */
      const clap_plugin_t *p = create(15);
      const clap_plugin_params_t *pa = p->get_extension(p, CLAP_EXT_PARAMS);
      char t[64];
      double v = -1;
      CHECK(pa->value_to_text(p, SYN + 4, 0, t, sizeof t) && !strcmp(t, "-"), "CONS 0: '%s'", t);
      CHECK(pa->value_to_text(p, SYN + 4, 7, t, sizeof t) && !strcmp(t, "B"), "CONS 7: '%s'", t);
      CHECK(pa->value_to_text(p, SYN + 4, 127, t, sizeof t) && !strcmp(t, "Z"), "CONS 127: '%s'", t);
      CHECK(pa->text_to_value(p, SYN + 4, "rr", &v) && pa->value_to_text(p, SYN + 4, v, t, sizeof t) && !strcmp(t, "RR")
            && pa->value_to_text(p, SYN + 4, v - 1, t, sizeof t) && !strcmp(t, "R"), "RR typed: %g", v);
      CHECK(pa->value_to_text(p, SYN + 2, 96, t, sizeof t) && !strcmp(t, "ON") && pa->value_to_text(p, SYN + 2, 10, t, sizeof t) && !strcmp(t, "OFF"), "V-SW: '%s'", t);
      clap_param_info_t info;
      CHECK(pa->get_info(p, SYN + 2, &info) && info.default_value == 96 && !strcmp(info.name, "V-SW"), "V-SW's default: %g", info.default_value);
      p->destroy(p);
      static float l2[N], r2[N];
      const Set hold[] = {{AMP + 2, 127}};
      render(15, hold, 1, 48, N, 44100, l, r, N);
      CHECK(rms(l, N / 2, N) > 1e-3, "a vowel: %g", rms(l, N / 2, N));
      const Set s[] = {{AMP + 2, 127}, {SYN + 4, 90}, {SYN + 5, 127}};   /* S, as long as it gets */
      render(15, s, 3, 48, N, 44100, l2, r2, N);
      CHECK(diff(l, l2, 0, N / 4) > 1e-4, "a consonant in front of it: %g", diff(l, l2, 0, N / 4));
      const Set other[] = {{AMP + 2, 127}, {SYN, 20}, {SYN + 1, 110}};
      render(15, other, 3, 48, N, 44100, l2, r2, N);
      CHECK(diff(l, l2, N / 2, N) > 1e-4, "VOC1 and VOC2 make another vowel: %g", diff(l, l2, N / 2, N));
   }

   /* speed */
   {
      const clock_t t0 = clock();
      render(5, NULL, 0, 60, 66150, 44100, l, r, N);
      printf("FM+ STAT: %.1f%% of one core in real time\n", 100.0 * (double)(clock() - t0) / CLOCKS_PER_SEC / ((double)N / 44100));
   }
   entry->deinit();
   snprintf(folder, sizeof folder, "rm -rf '%s'", home);
   CHECK(!system(folder), "clean up");
   puts("PASS");
   return 0;
}
