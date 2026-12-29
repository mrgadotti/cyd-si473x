// Host test of include/rds.h: g++ -Wall -I include tools/test_rds.cpp -o /tmp/trds && /tmp/trds
#include <assert.h>
#include <stdlib.h>
#include "rds.h"

static const uint16_t PI_A = 0xB001, PI_B = 0xC002;

// errors: one digit a block, A to D
static bool send(RdsDecoder &r, uint16_t b, uint16_t c, uint16_t d, const char *errors = "0000", uint16_t pi = PI_A) {
  const uint16_t block[4] = {pi, b, c, d};
  uint8_t e[4];
  for (int i = 0; i < 4; i++) e[i] = errors[i] - '0';
  return r.feed(block, e);
}
static uint16_t pair(const char *s) { return uint8_t(s[0]) << 8 | uint8_t(s[1]); }
static const int PTY = 2 << 5;

// one transmission of all four segments
static void once(RdsDecoder &r, const char *s, const char *errors = "0000", bool isVersionB = false) {
  for (int i = 0; i < 4; i++) send(r, (isVersionB ? 0x0800 : 0) | PTY | i, 0xE0CD, pair(s + 2 * i), errors);
}
// two, what a name needs to show
static void name(RdsDecoder &r, const char *s, const char *errors = "0000", bool isVersionB = false) {
  once(r, s, errors, isVersionB);
  once(r, s, errors, isVersionB);
}
static void text2A(RdsDecoder &r, int i, const char *s, int flag = 0, const char *errors = "0000") {
  send(r, 0x2000 | PTY | flag << 4 | i, pair(s), pair(s + 2), errors);
}
static void text2Atwice(RdsDecoder &r, int i, const char *s, int flag = 0) {
  text2A(r, i, s, flag);
  text2A(r, i, s, flag);
}

int main() {
  RdsDecoder r;
  // a name shows when assembled twice; group 0A
  once(r, "RADIO 1 ");
  assert(!r.name[0] && r.pi == PI_A && r.pty == 2);
  once(r, "RADIO 1 ");
  assert(!strcmp(r.name, "RADIO 1"));

  // the last whole name stays until the next is confirmed
  once(r, "NEWS  FM");
  assert(!strcmp(r.name, "RADIO 1"));
  once(r, "NEWS  FM");
  assert(!strcmp(r.name, "NEWS  FM"));

  // scrolling messages with segments lost: the halves of two never make a name
  r.reset();
  for (int i = 0; i < 3; i++) {
    send(r, PTY | 2, 0, pair("PE"));
    send(r, PTY | 3, 0, pair("U "));
    send(r, PTY | 0, 0, pair("WH"));
    send(r, PTY | 1, 0, pair("AT"));
    once(r, "WHATSAPP");
    send(r, PTY | 0, 0, pair("EU"));
    send(r, PTY | 1, 0, pair("RO"));
    assert(strcmp(r.name, "WHATPEU"));
  }

  // too many errors: in block B the group is not used, in block D its characters are not; group 0B
  r.reset();
  name(r, "ROCK FM ", "0101", true);
  assert(!strcmp(r.name, "ROCK FM"));
  assert(!send(r, PTY | 0, 0, pair("XX"), "0200"));
  for (int i = 0; i < 3; i++) name(r, "????????", "0002");
  assert(!strcmp(r.name, "ROCK FM"));

  // control characters and accents
  r.reset();
  name(r, "A\x07" "B\x0B" "\x82\xF0" "C\x9B");
  assert(!strcmp(r.name, "A B eaCc"));

  // radio text: a pair counts when received twice; 2A ends at the carriage return
  r.reset();
  text2A(r, 0, "HELL");
  text2A(r, 1, "O\rzz");
  assert(!r.text[0]);
  text2A(r, 0, "HELL");
  text2A(r, 1, "O\rzz");
  assert(!strcmp(r.text, "HELLO"));
  // and each half of a segment by itself: C and D damaged in turn
  r.reset();
  for (int i = 0; i < 2; i++) {
    text2A(r, 0, "ABC\r", 0, "0002");
    text2A(r, 0, "ABC\r", 0, "0020");
  }
  assert(!strcmp(r.text, "ABC"));
  // one differing reception changes nothing
  text2A(r, 0, "XYZ\r");
  assert(!strcmp(r.text, "ABC"));

  // a new A/B flag, in two groups in a row, clears the text; one alone does not
  text2A(r, 1, "junk", 1);
  text2A(r, 1, "O\rzz", 0);
  assert(!strcmp(r.text, "ABC"));
  text2Atwice(r, 0, "BYE\r", 1);
  text2A(r, 0, "BYE\r", 1);
  assert(!strcmp(r.text, "BYE"));
  text2Atwice(r, 1, "tail", 0);
  assert(!r.text[0]);

  // without a carriage return: whole once the station repeats it; a lost segment keeps it back
  r.reset();
  text2Atwice(r, 0, "ONE ");
  text2Atwice(r, 2, "TEXT");
  text2A(r, 0, "ONE ");
  assert(!r.text[0]);
  text2Atwice(r, 1, "TWO ");
  assert(!r.text[0]);
  text2A(r, 2, "TEXT");
  assert(!strcmp(r.text, "ONE TWO TEXT"));
  // another message under the same flag: not mixed with the old one
  text2Atwice(r, 0, "NEW ");
  assert(!strcmp(r.text, "ONE TWO TEXT"));
  text2Atwice(r, 1, "ONE\r");
  assert(!strcmp(r.text, "NEW ONE"));

  // group 2B: two characters a segment, in block D
  r.reset();
  for (int i = 0; i < 2; i++) {
    send(r, 0x2800 | 0, PI_A, pair("AB"));
    send(r, 0x2800 | 1, PI_A, pair("C\r"));
  }
  assert(!strcmp(r.text, "ABC"));

  // group 4A: 2026-12-29 (MJD 61403) 13:05 UTC, offset -3 h; then one that crosses midnight
  r.reset();
  const long mjd = 61403;
  auto clock = [&](int hour, int minute, int offset, const char *errors) {
    send(r, 0x4000 | mjd >> 15, uint16_t((mjd & 0x7FFF) << 1 | hour >> 4),
         uint16_t((hour & 15) << 12 | minute << 6 | (offset < 0 ? 32 : 0) | abs(offset)), errors);
  };
  clock(13, 5, -6, "0001");
  assert(!r.clock[0]);
  clock(13, 5, -6, "0000");
  assert(!strcmp(r.clock, "10:05") && !strcmp(r.date, "29/12/2026"));
  clock(1, 0, -6, "0000");
  assert(!strcmp(r.clock, "22:00") && !strcmp(r.date, "28/12/2026"));

  // a stray PI drops its group; four in a row are another station, and nothing is left of the first
  r.reset();
  name(r, "STATIONA");
  for (int i = 0; i < 3; i++) assert(!send(r, PTY | 0, 0, pair("ST"), "0000", PI_B));
  assert(r.pi == PI_A && !strcmp(r.name, "STATIONA"));
  assert(send(r, PTY | 1, 0, pair("AT"), "0000", PI_B));
  assert(r.pi == PI_B && !r.name[0]);

  puts("rds: ok");
  return 0;
}
