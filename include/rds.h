// RDS decoder. Pure: fed with the four blocks of each group and their error levels, it gives only confirmed data.
// Host test: tools/test_rds.cpp
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// Error level of a block, as the Si473x reports it: 0 none, 1 = 1-2 bits corrected, 2 = 3-5 bits corrected,
// 3 uncorrectable. A block above this is not used.
const uint8_t RDS_MAX_ERRORS = 1;

// The RDS character set as ASCII: the screen fonts have nothing else. An accented letter loses its accent.
inline char rdsChar(uint8_t c) {
  if (c >= 32 && c < 127) return c;
  static const char ACCENTED[] = "aaeeiioouuNCSs  " "aaeeiioouuncsg  ";  // 0x80..0x9F
  static const char HIGHER[] = "AAAEwYOOTNRCSZTd" "aaaewyootnrcszt ";      // 0xE0..0xFF
  if (c >= 0x80 && c < 0xA0) return ACCENTED[c - 0x80];
  if (c >= 0xE0) return HIGHER[c - 0xE0];
  return ' ';
}

// The station name, 4 segments of two characters. Stations scroll messages through it, and segments of two of them
// must not be shown as one name: it shows when two assemblies in a row agree, each from its own receptions.
struct RdsName {
  char part[8], previous[9];
  uint8_t mask;

  void reset() { memset(this, 0, sizeof(*this)); }

  // True when name has been set.
  bool put(int i, const char *chars, char (&name)[9]) {
    if ((mask & (1 << i)) && memcmp(part + 2 * i, chars, 2)) mask = 0;  // another message has begun
    memcpy(part + 2 * i, chars, 2);
    mask |= 1 << i;
    if (mask != 15) return false;
    mask = 0;
    bool isAgain = !memcmp(previous, part, 8);
    memcpy(previous, part, 8);
    if (isAgain) memcpy(name, part, 8);
    return isAgain;
  }
};

// The radio text, up to 32 pairs of characters. A pair counts after two equal receptions: in a weak signal even a
// block reported free of errors can be wrong. One that differs from the confirmed one starts another message.
struct RdsText {
  uint8_t heard[32][2], confirmed[32][2];
  uint32_t heardMask, confirmedMask;
  uint32_t lengthMask;  // the pairs heard of the message being sent, which tell its length

  void reset() { memset(this, 0, sizeof(*this)); }

  // True when this repeats what was already confirmed.
  bool put(int i, const uint8_t *chars) {
    uint32_t bit = 1u << i;
    bool isAgain = (heardMask & bit) && !memcmp(heard[i], chars, 2);
    heardMask |= bit;
    lengthMask |= bit;
    memcpy(heard[i], chars, 2);
    if (!isAgain) return false;
    bool isKnown = (confirmedMask & bit) && !memcmp(confirmed[i], chars, 2);
    if ((confirmedMask & bit) && !isKnown) {
      confirmedMask = 0;
      lengthMask = bit;
    }
    memcpy(confirmed[i], chars, 2);
    confirmedMask |= bit;
    return isKnown;
  }
};

struct RdsDecoder {
  // what may be shown: empty or 0 until confirmed
  char name[9], text[65], clock[6], date[11];
  uint16_t pi;
  uint8_t pty;

  RdsName nameParts;
  RdsText textParts;
  uint16_t heardPi;
  uint8_t heardPty, piCount, ptyCount;
  int8_t textFlag, heardFlag;  // the A/B flag of the radio text, -1: none yet

  RdsDecoder() { reset(); }

  void reset() {
    name[0] = text[0] = clock[0] = date[0] = 0;
    pi = heardPi = 0;
    pty = heardPty = piCount = ptyCount = 0;
    textFlag = heardFlag = -1;
    nameParts.reset();
    textParts.reset();
  }

  // One group: blocks A to D and their error levels. False if it is too damaged to use.
  bool feed(const uint16_t block[4], const uint8_t errors[4]) {
    const uint16_t b = block[1];
    if (errors[1] > RDS_MAX_ERRORS) return false;  // it says what the other blocks are
    const bool isUsableC = errors[2] <= RDS_MAX_ERRORS, isUsableD = errors[3] <= RDS_MAX_ERRORS;

    // Block A is the same in every group of a station. A weak signal also gives groups of shifted or invented blocks,
    // even some reported free of errors: another PI drops the group, several in a row are another station.
    if (errors[0] <= RDS_MAX_ERRORS && block[0]) {
      piCount = block[0] != heardPi ? 1 : piCount < 255 ? piCount + 1 : 255;
      heardPi = block[0];
      if (block[0] != pi) {
        if (piCount >= (pi ? 4 : 2)) {
          if (pi) reset();
          pi = heardPi = block[0];
        } else if (pi) return false;
      }
    }
    if (!errors[1]) {
      uint8_t type = (b >> 5) & 31;
      ptyCount = type != heardPty ? 1 : ptyCount < 255 ? ptyCount + 1 : 255;
      heardPty = type;
      if (ptyCount >= (pty ? 4 : 2)) pty = type;
    }

    const int group = b >> 12;
    const bool isVersionB = b & 0x0800;
    if (group == 0 && isUsableD) {
      const char chars[2] = {rdsChar(block[3] >> 8), rdsChar(block[3] & 255)};
      if (nameParts.put(b & 3, chars, name)) trim(name, 8);
    }
    else if (group == 2) {
      // the flag too may be wrong: it changes when two text groups in a row say so
      const int8_t flag = (b >> 4) & 1;
      const bool isAgain = flag == heardFlag;
      heardFlag = flag;
      if (textFlag >= 0 && flag != textFlag) {
        if (!isAgain) return true;
        textParts.reset();
        text[0] = 0;
      }
      textFlag = flag;
      // version A: two pairs a segment, in blocks C and D. Version B: one pair, in block D.
      const int i = b & 15;
      if (isVersionB) {
        if (isUsableD) putText(i, block[3], 16);
      } else {
        if (isUsableC) putText(2 * i, block[2], 32);
        if (isUsableD) putText(2 * i + 1, block[3], 32);
      }
    }
    // the time comes once a minute, too rarely to wait for a repeat: only free of errors
    else if (group == 4 && !isVersionB && !errors[1] && !errors[2] && !errors[3]) putTime(b, block[2], block[3]);
    return true;
  }

 private:
  // Complete: every pair up to the carriage return; without one, all of them, or all those heard once the station
  // starts repeating them.
  void putText(int i, uint16_t value, int pairs) {
    const uint8_t chars[2] = {uint8_t(value >> 8), uint8_t(value)};
    bool isRepeat = textParts.put(i, chars);
    int highest = 31;
    while (highest > 0 && !(textParts.lengthMask & (1u << highest))) highest--;
    char line[65];
    int length = 0;
    for (int k = 0; k < pairs; k++) {
      if (!(textParts.confirmedMask & (1u << k))) return;
      for (uint8_t c : textParts.confirmed[k]) {
        if (c == '\r') {
          memcpy(text, line, length);
          trim(text, length);
          return;
        }
        line[length++] = rdsChar(c);
      }
      if (isRepeat && k == highest) break;
    }
    if (!isRepeat && length < 2 * pairs) return;
    memcpy(text, line, length);
    trim(text, length);
  }

  // Group 4A: UTC as a modified Julian day, hour and minute, and the local offset in half hours
  void putTime(uint16_t b, uint16_t c, uint16_t d) {
    long day = long(b & 3) << 15 | c >> 1;
    int hour = (c & 1) << 4 | d >> 12, minute = (d >> 6) & 63, offset = d & 31;
    if (day < 60310 || day > 88000 || hour > 23 || minute > 59 || offset > 28) return;  // 2024 to 2099
    time_t local = time_t(day - 40587) * 86400 + hour * 3600 + minute * 60 + (d & 32 ? -offset : offset) * 1800;
    struct tm t;
    gmtime_r(&local, &t);
    snprintf(clock, sizeof(clock), "%02u:%02u", unsigned(t.tm_hour) % 100, unsigned(t.tm_min) % 100);
    snprintf(date, sizeof(date), "%02u/%02u/%04u", unsigned(t.tm_mday) % 100, unsigned(t.tm_mon + 1) % 100,
             unsigned(t.tm_year + 1900) % 10000);
  }

  static void trim(char *s, int length) {
    while (length > 0 && s[length - 1] == ' ') length--;
    s[length] = 0;
  }
};
