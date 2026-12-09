/* Mono Extra's panel driven by a script, with no editor: the bundle's plug-in through its panel extension. The
 * script's language is the one the lab's whole-unit harness takes, so one script can run on both.
 * usage: panel_script "build/Mono Extra.clap" script|-
 *   boot                    (nothing here)
 *   press NAME / release NAME / tap NAME    (2048 frames pass after a press or a release) NAME: TRIG1..16 TRACK1..6 TEMPO FUNCTION KIT PATTERN YES NO UP DOWN LEFT RIGHT
 *                           BANKGROUP BANKA..D REC PLAY STOP PAGENEXT PAGEPREV SCALE TRIGSEL PAGE1..7 (tap: 2048 frames down, 6400 up)
 *   enc NAME DELTA          A..H LEVEL MASTER, an encoder's clicks
 *   run N                   N frames of audio (the panel's clock moves with them)
 *   lcd [FILE.pgm]          the LCD as 64 lines of # and ., or a PGM (a lit pixel black, as the lab's)
 *   leds                    every LED that is lit
 *   midi B0 B1 [B2]         a MIDI message in (hex)
 *   midiout [all]           the MIDI it sent since the last one (hex); all: with the clock's ticks
 *   sysex FILE midi         the file as one SysEx message from the host (without "midi": the editor's Import SysEx)
 *   host play|stop [BPM]    the host's transport
 *   get ID / set ID VALUE   a parameter
 *   level                   the peak of each output since the last one, in 24-bit units
 *   save FILE / load FILE   the state
 *   ram ADDR LEN            the unit's memory as the plug-in keeps it (hex address; LEN decimal or 0x..)
 *   export WHAT FILE        the memory as a file of the unit's SysEx dumps: all, kit, pat (and its kit), songs (with patterns and kits)
 *   sysex FILE              a file of the unit's SysEx dumps read as the editor's Import SysEx reads it; what was taken
 *   echo TEXT */
#include <clap/clap.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/mono_extra_panel.h"

#define DIE(...) do { printf("panel_script: "); printf(__VA_ARGS__); puts(""); exit(2); } while (0)
typedef union { clap_event_header_t h; clap_event_param_value_t v; clap_event_midi_t m; clap_event_midi_sysex_t x; } Event;
static Event in_ev[64];
static uint32_t in_n;
static uint32_t ev_size(const clap_input_events_t *e) { (void)e; return in_n; }
static const clap_event_header_t *ev_get(const clap_input_events_t *e, uint32_t i) { (void)e; return &in_ev[i].h; }
static const clap_input_events_t in_events = {NULL, ev_size, ev_get};
static uint8_t midi_out[65536][3];
static int midi_n;
static struct { int at; uint32_t size; uint8_t *d; } sx_out[64];   /* the SysEx it sent: before which message, and its bytes */
static int sx_n;
static bool out_push(const clap_output_events_t *o, const clap_event_header_t *h) {
   (void)o;
   if (h->type == CLAP_EVENT_MIDI && midi_n < 65536) memcpy(midi_out[midi_n++], ((const clap_event_midi_t *)h)->data, 3);   /* the clock is left out, as the unit's harness leaves it */
   if (h->type == CLAP_EVENT_MIDI_SYSEX && sx_n < 64) {
      const clap_event_midi_sysex_t *e = (const clap_event_midi_sysex_t *)h;
      sx_out[sx_n].at = midi_n;
      sx_out[sx_n].size = e->size;
      memcpy(sx_out[sx_n++].d = malloc(e->size ? e->size : 1), e->buffer, e->size);
   }
   return true;
}
static void midi_print(bool all) {   /* as the unit's harness prints it */
   int s = 0;
   for (int i = 0; i <= midi_n; ++i) {
      for (; s < sx_n && sx_out[s].at == i; ++s) {
         printf("sysex");
         for (uint32_t k = 0; k < sx_out[s].size; ++k) printf(" %02x", sx_out[s].d[k]);
         puts("");
         free(sx_out[s].d);
      }
      if (i < midi_n && (midi_out[i][0] != 0xf8 || all)) printf("%02x %02x %02x\n", midi_out[i][0], midi_out[i][1], midi_out[i][2]);
   }
   midi_n = sx_n = 0;
}
static const clap_output_events_t out_events = {NULL, out_push};
static int callbacks;
static void h_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; (void)f; }
static void h_clear(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static void h_nothing(const clap_host_t *h) { (void)h; }
static void h_callback(const clap_host_t *h) { (void)h; ++callbacks; }
static const clap_host_params_t h_params = {h_rescan, h_clear, h_nothing};
static const void *h_ext(const clap_host_t *h, const char *id) { (void)h; return !strcmp(id, CLAP_EXT_PARAMS) ? &h_params : NULL; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "panel_script", "", "", "1", h_ext, h_nothing, h_nothing, h_callback};

static const clap_plugin_t *p;
static const mx_panel_ext_t *px;
static double now, host_beat, host_bpm = 120;
static int host_playing;
static float peak[6];
static FILE *rec;   /* "audio": outputs A and B go here */
static XPanel panel;

static void run(uint32_t frames) {
   static float o[6][64], i[2][64];
   while (frames) {
      const uint32_t n = frames < 64 ? frames : 64;
      float *ob[3][2] = {{o[0], o[1]}, {o[2], o[3]}, {o[4], o[5]}}, *ib[2] = {i[0], i[1]};
      clap_audio_buffer_t out[3], in;
      memset(out, 0, sizeof out);
      memset(&in, 0, sizeof in);
      for (int b = 0; b < 3; ++b) { out[b].data32 = ob[b]; out[b].channel_count = 2; }
      in.data32 = ib;
      in.channel_count = 2;
      clap_event_transport_t tr;
      memset(&tr, 0, sizeof tr);
      tr.tempo = host_bpm;
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO | (host_playing ? CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE : 0);
      tr.song_pos_beats = (clap_beattime)llround(host_beat * CLAP_BEATTIME_FACTOR);
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = n;
      pr.steady_time = -1;
      pr.transport = &tr;
      pr.audio_outputs = out;
      pr.audio_outputs_count = 3;
      pr.audio_inputs = &in;
      pr.audio_inputs_count = 1;
      pr.in_events = &in_events;
      pr.out_events = &out_events;
      if (p->process(p, &pr) == CLAP_PROCESS_ERROR) DIE("process failed");
      in_n = 0;
      for (int c = 0; c < 6; ++c) for (uint32_t k = 0; k < n; ++k) if (fabsf(o[c][k]) > peak[c]) peak[c] = fabsf(o[c][k]);
      if (rec) for (uint32_t k = 0; k < n; ++k) for (int c = 0; c < 2; ++c) { const int32_t v = (int32_t)lrintf(o[c][k] * 8388608.0f); fwrite(&v, 4, 1, rec); }
      if (host_playing) host_beat += n * host_bpm / 60 / 44100;
      frames -= n;
      now += n / 44100.0;
      if (callbacks) { callbacks = 0; p->on_main_thread(p); }
      px->panel(p, now, &panel);
   }
}

static int button(const char *s) {
   static const struct { const char *name; int b; } one[] = {{"TEMPO", XB_TEMPO}, {"FUNCTION", XB_FUNCTION}, {"KIT", XB_KIT}, {"PATTERN", XB_PATTERN},
      {"YES", XB_YES}, {"NO", XB_NO}, {"UP", XB_UP}, {"DOWN", XB_DOWN}, {"LEFT", XB_LEFT}, {"RIGHT", XB_RIGHT}, {"BANKGROUP", XB_BANKGROUP},
      {"REC", XB_REC}, {"PLAY", XB_PLAY}, {"STOP", XB_STOP}, {"PAGENEXT", XB_PAGE_NEXT}, {"PAGEPREV", XB_PAGE_PREV}, {"SCALE", XB_SCALE}, {"TRIGSEL", XB_TRIGSEL}};
   int n;
   if (sscanf(s, "TRIG%d", &n) == 1 && n >= 1 && n <= 16 && strncmp(s, "TRIGS", 5)) return XB_TRIG1 + n - 1;
   if (sscanf(s, "TRACK%d", &n) == 1 && n >= 1 && n <= 6) return XB_TRACK1 + n - 1;
   if (sscanf(s, "PAGE%d", &n) == 1 && n >= 1 && n <= 7) return XB_PAGE_SYN + n - 1;
   if (!strncmp(s, "BANK", 4) && s[4] >= 'A' && s[4] <= 'D' && !s[5]) return XB_BANK_A + s[4] - 'A';
   for (unsigned i = 0; i < sizeof one / sizeof *one; ++i) if (!strcmp(s, one[i].name)) return one[i].b;
   DIE("no button %s", s);
}
static const char *const led_name[XL_COUNT] = {"TRACK1", "TRACK2", "TRACK3", "TRACK4", "TRACK5", "TRACK6",
   "TRIG1", "TRIG2", "TRIG3", "TRIG4", "TRIG5", "TRIG6", "TRIG7", "TRIG8", "TRIG9", "TRIG10", "TRIG11", "TRIG12", "TRIG13", "TRIG14", "TRIG15", "TRIG16",
   "SYN", "AMP", "FILT", "EFX", "LFO1", "LFO2", "LFO3", "PAGE1", "PAGE2", "PAGE3", "PAGE4", "TS-AMP", "TS-FILT", "TS-LFO", "A-D", "E-H", "REC", "TEMPO", "PATTERN", "SONG"};

static int64_t f_write(const clap_ostream_t *s, const void *b, uint64_t n) { return (int64_t)fwrite(b, 1, n, s->ctx); }
static int64_t f_read(const clap_istream_t *s, void *b, uint64_t n) { return (int64_t)fread(b, 1, n, s->ctx); }

int main(int argc, char **argv) {
   if (argc < 3) DIE("usage: panel_script bundle script|-");
   char path[2048], line[1024], a[512], b[512];
   snprintf(path, sizeof path, "%s/Contents/MacOS/Mono Extra", argv[1]);
   void *lib = dlopen(path, RTLD_NOW);
   const clap_plugin_entry_t *entry = lib ? dlsym(lib, "clap_entry") : NULL;
   if (!entry || !entry->init(argv[1])) DIE("cannot load %s", path);
   const clap_plugin_factory_t *f = entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
   p = f->create_plugin(f, &host, "works.reconstruction.monoextra");
   if (!p || !p->init(p) || !p->activate(p, 44100, 1, 4096)) DIE("cannot create the plug-in");
   px = p->get_extension(p, MX_PANEL_EXT);
   const clap_plugin_params_t *params = p->get_extension(p, CLAP_EXT_PARAMS);
   const clap_plugin_state_t *state = p->get_extension(p, CLAP_EXT_STATE);
   if (!px || !params || !state) DIE("no panel extension");
   px->as_unit(p);   /* the scripts were compared with the unit: its start, not the plug-in's own */
   FILE *in = strcmp(argv[2], "-") ? fopen(argv[2], "r") : stdin;
   if (!in) DIE("cannot read %s", argv[2]);
   run(64);
   while (fgets(line, sizeof line, in)) {
      int n = 0, v = 0;
      double x = 0;
      a[0] = b[0] = 0;
      if (sscanf(line, "%511s", a) < 1 || a[0] == '#') continue;
      const char *rest = strstr(line, a) + strlen(a);
      sscanf(rest, "%511s", b);
      if (!strcmp(a, "boot")) continue;
      else if (!strcmp(a, "press")) { px->button(p, button(b), true); run(2048); }   /* the frames the lab's harness lets pass, so a script keeps time on both */
      else if (!strcmp(a, "release")) { px->button(p, button(b), false); run(2048); }
      else if (!strcmp(a, "tap")) { px->button(p, button(b), true); run(2048); px->button(p, button(b), false); run(6400); }
      else if (!strcmp(a, "enc") && sscanf(rest, "%511s %d", b, &v) == 2) {
         const int k = !strcmp(b, "LEVEL") ? XN_LEVEL : !strcmp(b, "MASTER") ? XN_MASTER : b[0] >= 'A' && b[0] <= 'H' && !b[1] ? XN_DATA_A + b[0] - 'A' : -1;
         if (k < 0) DIE("no encoder %s", b);
         for (int i = 0; i < abs(v); ++i) { px->turn(p, k, v < 0 ? -1 : 1); run(256); }
         run(2048);
      }
      else if (!strcmp(a, "run") && sscanf(rest, "%d", &n) == 1) run((uint32_t)n);
      else if (!strcmp(a, "lcd")) {
         px->panel(p, now, &panel);
         if (b[0]) {
            FILE *o = fopen(b, "wb");
            if (!o) DIE("cannot write %s", b);
            fputs("P5\n128 64\n255\n", o);
            for (int i = 0; i < XLCD_W * XLCD_H; ++i) fputc(panel.lcd[i] ? 0 : 255, o);
            fclose(o);
         } else for (int y = 0; y < XLCD_H; ++y) { for (int i = 0; i < XLCD_W; ++i) putchar(panel.lcd[y * XLCD_W + i] ? '#' : '.'); putchar('\n'); }
      }
      else if (!strcmp(a, "leds")) {
         static const char *const colour[4] = {"", "green", "red", "yellow"};
         px->panel(p, now, &panel);
         for (int i = 0; i < XL_COUNT; ++i) if (panel.led[i]) printf("%s%s%s ", led_name[i], i <= XL_TRIG16 ? ":" : "", i <= XL_TRIG16 ? colour[panel.led[i] & 3] : "");
         putchar('\n');
      }
      else if (!strcmp(a, "midi")) {
         unsigned m[3] = {0, 0, 0};
         if (sscanf(rest, "%x %x %x", &m[0], &m[1], &m[2]) < 2) DIE("midi B0 B1 [B2]");
         if (in_n == 64) run(64);
         in_ev[in_n++].m = (clap_event_midi_t){{sizeof(clap_event_midi_t), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI, 0}, 0, {(uint8_t)m[0], (uint8_t)m[1], (uint8_t)m[2]}};
      }
      else if (!strcmp(a, "midiout")) midi_print(strstr(rest, "all") != NULL);
      else if (!strcmp(a, "host")) { host_playing = !strcmp(b, "play"); if (host_playing) host_beat = 0; if (sscanf(rest, "%*s %lf", &x) == 1) host_bpm = x; run(64); }
      else if (!strcmp(a, "get") && sscanf(rest, "%d", &n) == 1) { if (!params->get_value(p, (clap_id)n, &x)) DIE("no parameter %d", n); printf("%d = %g\n", n, x); }
      else if (!strcmp(a, "set") && sscanf(rest, "%d %lf", &n, &x) == 2) {
         in_ev[in_n++].v = (clap_event_param_value_t){{sizeof(clap_event_param_value_t), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)n, NULL, -1, -1, -1, -1, x};
         run(64);
      }
      else if (!strcmp(a, "audio") && sscanf(rest, "%d %511s", &n, b) == 2) {   /* as the lab's harness: N frames of A/B appended as int32 */
         if (!(rec = fopen(b, "ab"))) DIE("cannot write %s", b);
         run((uint32_t)n);
         fclose(rec);
         rec = NULL;
      }
      else if (!strcmp(a, "level")) { for (int c = 0; c < 6; ++c) { printf("%c %.0f  ", 'A' + c, peak[c] * 8388608.0); peak[c] = 0; } putchar('\n'); }
      else if (!strcmp(a, "save") || !strcmp(a, "load")) {
         FILE *s = fopen(b, a[0] == 's' ? "wb" : "rb");
         if (!s) DIE("cannot open %s", b);
         const clap_ostream_t os = {s, f_write};
         const clap_istream_t is = {s, f_read};
         if (!(a[0] == 's' ? state->save(p, &os) : state->load(p, &is))) DIE("%s failed", a);
         fclose(s);
         run(64);
      }
      else if (!strcmp(a, "sysex")) {
         static uint8_t file[1 << 23];
         FILE *s = fopen(b, "rb");
         int t[7];
         if (!s) DIE("cannot open %s", b);
         const size_t got = fread(file, 1, sizeof file, s);
         fclose(s);
         if (strstr(rest, " midi")) {   /* "sysex FILE midi": as one message from the host, the way the unit's harness sends a file */
            if (in_n == 64) run(64);
            in_ev[in_n++].x = (clap_event_midi_sysex_t){{sizeof(clap_event_midi_sysex_t), 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI_SYSEX, 0}, 0, file, (uint32_t)got};
            run(64);
            for (int i = 0; i < 8; ++i) { if (callbacks) { callbacks = 0; p->on_main_thread(p); } run(64); }
            continue;
         }
         px->sysex(p, file, got, t);
         printf("sysex: %d kits, %d patterns, %d songs, %d slots, %d refused, %d other\n", t[0], t[1], t[2], t[3], t[4], t[5]);
         if (t[6]) printf("sysex: %d waveforms\n", t[6]);
         run(64);
      }
      else if (!strcmp(a, "export")) {   /* export all|kit|pat|songs FILE: the editor's Export SysEx */
         char what[16] = "", name[512] = "";
         int c[5];
         size_t size = 0;
         if (sscanf(rest, "%15s %511s", what, name) != 2) DIE("export all|kit|pat|songs FILE");
         uint8_t *bytes = px->sysex_out(p, !strcmp(what, "kit") ? XE_KIT : !strcmp(what, "pat") ? XE_PAT_KIT : !strcmp(what, "songs") ? XE_SONGS : !strcmp(what, "waves") ? XE_WAVES : XE_ALL, &size, c);
         FILE *s = fopen(name, "wb");
         if (!bytes || !s) DIE("cannot write %s", name);
         fwrite(bytes, 1, size, s);
         fclose(s);
         free(bytes);
         printf("export: %d kits, %d patterns, %d songs, %d slots, %d waveforms\n", c[0], c[1], c[2], c[3], c[4]);
         run(64);
      }
      else if (!strcmp(a, "ram")) {   /* as the lab's harness prints it: 32 bytes a line, ?? where the plug-in has nothing */
         unsigned long addr = strtoul(b, NULL, 16), len = 0;
         char l2[64] = "";
         sscanf(rest, "%*s %63s", l2);
         len = strtoul(l2, NULL, 0);
         static int16_t m[0x2000];
         if (len > 0x2000) len = 0x2000;
         px->memory(p, (uint32_t)addr, (uint32_t)len, m);
         for (unsigned long i = 0; i < len; ++i) {
            if (i % 32 == 0) printf("%s%08lx:", i ? "\n" : "", addr + i);
            if (m[i] < 0) printf(" ??"); else printf(" %02x", m[i]);
         }
         if (len) putchar('\n');
      }
      else if (!strcmp(a, "echo")) printf("== %s", rest + (*rest == ' '));   /* as the lab's harness prints it */
      else DIE("what is: %s", line);
   }
   p->deactivate(p);
   p->destroy(p);
   return 0;
}
