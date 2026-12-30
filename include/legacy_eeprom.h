// What the firmware before the plain NVS keys kept in the EEPROM emulation of arduino-esp32 (one 2048 byte blob,
// namespace and key "eeprom"), and the one time copy of it. No hardware: tools/test_legacy_eeprom.cpp runs it on the host.
#pragma once

#include <stddef.h>
#include <stdint.h>

const size_t LEGACY_EEPROM_SIZE = 2048;

enum StoredBlock { BLOCK_SETTINGS, BLOCK_TOUCH, BLOCK_CHIP, BLOCK_BANK, BLOCK_COUNT };

// the NVS key of each block (namespace "store"), and where the old blob had it
struct BlockInfo { const char *key; uint16_t legacyOffset, size; };
constexpr BlockInfo BLOCKS[BLOCK_COUNT] = {
  {"settings", 32, 164}, {"touch", 200, 10}, {"chip", 212, 36}, {"memories", 248, 1800}};

const char *const IMPORTED_KEY = "imported";

// Copies every block, then writes the mark: a copy cut short by a power failure runs again at the next boot.
// image: LEGACY_EEPROM_SIZE bytes. put(key, data, size) returns true once the value is written and read back.
template <typename Put> bool importLegacy(const uint8_t *image, Put put) {
  for (const BlockInfo &block : BLOCKS)
    if (!put(block.key, image + block.legacyOffset, block.size)) return false;
  const uint8_t done = 1;
  return put(IMPORTED_KEY, &done, sizeof(done));
}
