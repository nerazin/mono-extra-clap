/* The unit's SysEx dumps: a piece of its memory as it stands, packed, behind a header and before a checksum.
 *
 *    f0 00 20 3c 03 00 ID   version revision number   packed memory   checksum (2)   length (2)   f7
 *
 * The packing has two stages (the OS's 0x243848 and 0x243760; undone by 0x1000720). First runs: a byte repeated 2 to 127
 * times is (0x80 | count), byte; a single byte of 0x80 or more is 0x81, byte; a single byte below 0x80 is itself. Then
 * seven bytes become eight of 7 bits: the seven top bits first (the first byte's at bit 6), then the seven low parts; a
 * last group of fewer has as many low parts, and one of none is still its byte of top bits.
 * The checksum is the sum of the number and the packed bytes, 14 bits, high seven first; the length is the packed count
 * + 5 the same way (0x24574a checks both). No table and no code of the firmware is in here: only the layout.
 * C99, no allocation. */
#ifndef MONO_SIX_SYSEX_H
#define MONO_SIX_SYSEX_H
#include <stdint.h>
#include <string.h>

enum { MX_GLOBAL = 0x50, MX_GLOBAL_ASK, MX_KIT, MX_KIT_ASK, MX_LOAD_PATTERN = 0x57, MX_LOAD_KIT, MX_SAVE_KIT,
       MX_PATTERN = 0x67, MX_PATTERN_ASK, MX_SONG, MX_SONG_ASK };
enum { MX_KIT_SIZE = 0x2ba, MX_KIT_VERSION = 2, MX_PATTERN_SIZE = 0x1978, MX_PATTERN_VERSION = 6, MX_REVISION = 1 };
#define MX_PACKED(len) (((len) * 2 + 6) / 7 * 8 + 1)   /* the most a packing of len bytes takes */
#define MX_MESSAGE(len) (MX_PACKED(len) + 15)          /* and its whole message */
static const uint8_t mx_head[6] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00};

/* len bytes packed into dst (MX_PACKED(len) bytes at most); the count. `runs` is scratch of 2 x len bytes. */
static int mx_pack(const uint8_t *src, int len, uint8_t *dst, uint8_t *runs) {
   int n = 0, out = 0;
   for (int i = 0; i < len;) {
      const uint8_t c = src[i];
      int run = 1;
      while (run < 127 && i + run < len && src[i + run] == c) ++run;
      if (run > 1) runs[n++] = (uint8_t)(0x80 | run);
      else if (c & 0x80) runs[n++] = 0x81;
      runs[n++] = c;
      i += run;
   }
   for (int i = 0; i <= n; i += 7) {   /* i == n: the byte of top bits that ends a whole number of sevens */
      uint8_t top = 0;
      for (int k = 0; k < 7 && i + k < n; ++k) {
         if (runs[i + k] & 0x80) top |= (uint8_t)(0x40 >> k);
         dst[out + 1 + k] = runs[i + k] & 0x7f;
      }
      dst[out] = top;
      out += 1 + (n - i < 7 ? n - i : 7);
   }
   return out;
}

/* n packed bytes back into dst; the count, or -1 when it is more than cap. A run's count of 0 writes nothing, a count
 * with no byte after it neither, as 0x1000720 has it. */
static int mx_unpack(const uint8_t *src, int n, uint8_t *dst, int cap) {
   int out = 0, count = -1;   /* count: a run's, its byte still to come */
   for (int i = 0; i < n; i += 8)
      for (int k = 0; k < 7 && i + 1 + k < n; ++k) {
         const uint8_t b = (uint8_t)((src[i + 1 + k] & 0x7f) | (src[i] << (k + 1) & 0x80));
         if (count >= 0) {
            if (count > cap - out) return -1;
            memset(dst + out, b, (size_t)count);
            out += count;
            count = -1;
         } else if (b & 0x80) count = b & 0x7f;
         else {
            if (out >= cap) return -1;
            dst[out++] = b;
         }
      }
   return out;
}

/* A dump's whole message into out (MX_MESSAGE(len) bytes at most); its length. `runs` as mx_pack's. */
static int mx_dump(int id, int version, int number, const uint8_t *mem, int len, uint8_t *out, uint8_t *runs) {
   memcpy(out, mx_head, 6);
   out[6] = (uint8_t)id;
   out[7] = (uint8_t)version;
   out[8] = MX_REVISION;
   out[9] = (uint8_t)(number & 0x7f);
   const int n = mx_pack(mem, len, out + 10, runs);
   unsigned sum = out[9];
   for (int i = 0; i < n; ++i) sum += out[10 + i];
   out[10 + n] = (uint8_t)(sum >> 7 & 0x7f);
   out[11 + n] = (uint8_t)(sum & 0x7f);
   out[12 + n] = (uint8_t)((n + 5) >> 7 & 0x7f);
   out[13 + n] = (uint8_t)((n + 5) & 0x7f);
   out[14 + n] = 0xf7;
   return n + 15;
}

/* A message of n bytes, f0 to f7: its ID, or -1 if it is not the unit's. */
static int mx_id(const uint8_t *msg, int n) {
   return n >= 8 && !memcmp(msg, mx_head, 6) && msg[n - 1] == 0xf7 ? msg[6] : -1;
}
/* A dump's memory out of its message: the count unpacked into mem (cap at most), or -1 when the message is short, its
 * checksum or its length is wrong, or it holds more than cap. *version and *number are its. */
static int mx_place = -1;   /* Mono Extra: a dump opened goes to this place, not its own (SYSEX RECEIVE's SPEC; main thread, -1 its own) */
static int mx_open(const uint8_t *msg, int n, int *version, int *number, uint8_t *mem, int cap) {
   const int packed = n - 15;
   if (mx_id(msg, n) < 0 || packed < 0) return -1;
   unsigned sum = 0;
   for (int i = 9; i < 10 + packed; ++i) sum += msg[i];
   if ((sum & 0x3fff) != (unsigned)(msg[10 + packed] << 7 | msg[11 + packed])) return -1;
   if (((packed + 5) & 0x3fff) != (msg[12 + packed] << 7 | msg[13 + packed])) return -1;
   *version = msg[7];
   *number = mx_place >= 0 ? mx_place : msg[9];
   return mx_unpack(msg + 10, packed, mem, cap);
}

/* ---- a kit's memory, 0x2ba bytes (the OS's kit at 0x700028; init 0x24333a, load 0x2495ac) ----------------------------
 * +0x000 the name, 11 bytes (0xff first: none yet)      +0x1c1 six machines, the unit's numbers
 * +0x00b six track levels                                +0x1c7 six routing bytes: word 37's low eight bits
 * +0x011 six tracks x nine pages x eight: SYN AMP FILT   +0x1ce a word, two bits a track: the bus an FX track reads
 *        EFX LFO1 LFO2 LFO3, the track's MIDI page, and  +0x1d0 MIRR R/L, +0x1d1 MIRR U/D, a bit a track
 *        MULTI ENV's ATK DEC SUS REL with its PORT       +0x1d2 KIT ASSIGN: PAGE, +0x21a DEST, +0x262 ADD, each six
 * +0x2aa LP KEY, +0x2ab HP KEY, +0x2ac PORTAMENTO               tracks x six sources (JOY R L U D, VEL, KEY) x two rows
 *        ALWAYS, a bit a track                           +0x2ad six TRIG POS: a track, or 0xff
 * +0x2b3 LEGATO AMP, +0x2b4 FILT, +0x2b5 LFO, a bit a    +0x2b6 MULTI MODE, +0x2b7 TIMING, +0x2b8 the split's KEY,
 *        track                                            +0x2b9 its TRACK                                          */
enum { XK_NAME = 0, XK_LEVEL = 0x0b, XK_PAGES = 0x11, XK_PER = 72, XK_MACHINE = 0x1c1, XK_ROUTE = 0x1c7, XK_BUS_SEL = 0x1ce,
       XK_MIRR = 0x1d0, XK_ROW_PAGE = 0x1d2, XK_ROW_DEST = 0x21a, XK_ROW_ADD = 0x262, XK_LP_KEY = 0x2aa, XK_HP_KEY, XK_PORTA,
       XK_TRIG_POS, XK_LEGATO = 0x2b3, XK_MODE = 0x2b6, XK_TIMING, XK_SPLIT_KEY, XK_SPLIT_TRACK };

/* ---- a pattern's memory, 0x1978 bytes (the OS's pattern at 0x716ae4; cleared by 0x22d0b8) ----------------------------
 * +0x000 thirteen masks of 64 steps (a bit a step, the high half first), each for six tracks: +0x00 AMP trig, +0x30
 *        FILT trig, +0x60 LFO trig, +0x90 NOTE OFF, +0x120 trigless, +0x150 chord, +0x1b0 slide, +0x1e0 swing; the
 *        other five are the MIDI tracks'
 * +0x270 the swing amount, four bytes       +0x274 the lock slots' table: six tracks x eight pages, a bit a parameter
 * +0x2a4 six tracks' 64 pitches, 0xff none  +0x424 length, +0x425 speed, +0x426 kit
 * +0x427 TRANSPOSE: the pattern's, six tracks', six SCALE, six KEY; then the MIDI tracks' eighteen
 * +0x44c the arpeggiators, six of each: PLAY | OJMP << 3, +0x452 MODE, +0x458 RNGE, +0x45e SPD, +0x464 the trig
 *        switches, +0x46a the rhythm track's length, +0x470 six rhythm tracks of 16; +0x4d0 the MIDI tracks'
 * +0x554 how many chord notes               +0x557 62 lock slots x 64 steps, 0xff none
 * +0x17f8 the chord notes, two bytes each: step | track << 6 | note << 9, by step
 * A locked parameter's slot is the count of the table's bits before its own, by track, page and parameter. */
enum { XP_AMP = 0x000, XP_FILT = 0x030, XP_LFO = 0x060, XP_OFF = 0x090, XP_NONE = 0x120, XP_CHORD = 0x150, XP_SLIDE = 0x1b0,
       XP_SWING = 0x1e0, XP_MIDI_SWING = 0x240, XP_AMOUNT = 0x270, XP_SLOTS = 0x274, XP_PITCH = 0x2a4, XP_LENGTH = 0x424, XP_SPEED,
       XP_KIT, XP_TR, XP_TR_TRACK, XP_TR_SCALE = 0x42e, XP_TR_KEY = 0x434, XP_ARP_PLAY = 0x44c, XP_ARP_MODE = 0x452,
       XP_ARP_RANGE = 0x458, XP_ARP_SPEED = 0x45e, XP_ARP_TRIGS = 0x464, XP_ARP_LENGTH = 0x46a, XP_ARP_STEPS = 0x470,
       XP_MIDI_ARP = 0x4d0, XP_CHORDS = 0x554, XP_LOCKS = 0x557, XP_LOCK_SLOTS = 62, XP_CHORD_LIST = 0x17f8, XP_CHORD_MAX = 192 };

static uint64_t mx_mask(const uint8_t *b) {
   uint64_t m = 0;
   for (int i = 0; i < 8; ++i) m = m << 8 | b[i];
   return m;
}
static void mx_put_mask(uint8_t *b, uint64_t m) {
   for (int i = 0; i < 8; ++i) b[i] = (uint8_t)(m >> (56 - 8 * i));
}
/* A cleared pattern, as the unit clears one: 16 steps, no trig, the first 32 steps' every second one in the swing
 * tracks, the arpeggiators off at 16ths over eight steps. */
static void mx_pattern_clear(uint8_t *b) {
   memset(b, 0, MX_PATTERN_SIZE);
   for (int t = 0; t < 6; ++t) {
      memset(b + XP_SWING + 8 * t + 4, 0xaa, 4);
      memset(b + XP_MIDI_SWING + 8 * t + 4, 0xaa, 4);
      b[XP_ARP_SPEED + t] = b[XP_MIDI_ARP + 18 + t] = 5;
      b[XP_ARP_TRIGS + t] = 7;
      b[XP_ARP_LENGTH + t] = b[XP_MIDI_ARP + 24 + t] = 8;
   }
   memset(b + XP_PITCH, 0xff, 6 * 64);
   b[XP_LENGTH] = 16;
   memset(b + XP_ARP_STEPS, 0x40, 6 * 16);
   memset(b + XP_MIDI_ARP + 30, 0x40, 6 * 16);
   memset(b + XP_LOCKS, 0xff, XP_LOCK_SLOTS * 64);
}

#endif
