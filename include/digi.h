#pragma once

// The DIGI (FT8/FT4) and CW decoders on the board: a task on core 0 that owns the audio input and every buffer.
// digiStart() and digiStop() belong to loopTask. The display task reads g_digi between digiLock() and digiUnlock().

#include <Arduino.h>
#include "digi_core.h"

enum DigiMode : uint8_t { DIGI_FT8, DIGI_FT4, DIGI_CW };
enum DigiStatus : uint8_t {
  DIGI_STARTING, DIGI_SYNCING, DIGI_NO_CLOCK, DIGI_WAITING, DIGI_RECEIVING, DIGI_DECODING, DIGI_LISTENING,
  DIGI_NO_MEMORY, DIGI_NO_AUDIO
};

const int DIGI_ROWS = 100;         // decodes kept (on the heap), to scroll back through
const int DIGI_WATER_ROWS = 50;    // of the waterfall, two 4 bit indexes a byte; the axis labels are below
const int DIGI_SLOT_ROWS = DIGI_WATER_ROWS / 2;  // FT8 and FT4: two whole slots in view
const int DIGI_CW_TEXT = 500;      // characters kept

struct DigiRow {
  char       time[7];  // hhmmss of the slot: UTC, or since the start when the clock is not set (demo)
  DigiDecode decode;
};

struct DigiShared {
  DigiRow *rows;  // ring of DIGI_ROWS: decode i is at i % DIGI_ROWS; on the heap while a screen is open, like text
  uint32_t decodeCount;
  char    *text;  // ring of DIGI_CW_TEXT CW characters
  uint32_t textCount;
  uint8_t *water;  // ring of rows of DIGI_WATER_COLS / 2 bytes, the even column low; nullptr while not allocated
  uint32_t waterCount;
  int8_t slotPhase;  // rows y (0: newest) with y % DIGI_SLOT_ROWS == slotPhase start a slot; -1: no slots
  uint32_t generation;  // of this run and of CLEAR: what the display holds is stale when it changes
};
extern DigiShared g_digi;
void digiLock();
void digiUnlock();

void digiStart(DigiMode mode, bool isDemo, int spanHz);  // audio from 0 to spanHz is shown and decoded
void digiStop();  // returns when the buffers are freed
void digiClear();
DigiStatus digiStatus();
int digiCwWpm();
// The chosen tone is kept until power off, 700 (the CW offset of the receiver) at first
void digiTurnCwTone(int detents);  // from the tone in use; taken at once
int digiCwTone();                  // in use: the chosen one, within the audio that passes
bool digiCwKey();  // a tone is being received

#ifdef UI_TEST
extern uint32_t g_digiDecodeMs, g_digiDecodeMaxMs, g_digiSlots, g_digiStackFree;
#endif
