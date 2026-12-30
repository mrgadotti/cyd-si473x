// Host self-check of include/legacy_eeprom.h:
//     g++ -Wall -I include tools/test_legacy_eeprom.cpp -o /tmp/test_legacy && /tmp/test_legacy
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
#include "legacy_eeprom.h"

int main() {
  static uint8_t image[LEGACY_EEPROM_SIZE];
  for (size_t i = 0; i < sizeof(image); i++) image[i] = i * 7;

  std::map<std::string, std::vector<uint8_t>> store;
  std::vector<std::string> order;
  int failAt = -1;  // the write that fails, as a power cut would
  auto put = [&](const char *key, const void *data, size_t size) {
    if (int(order.size()) == failAt) return false;
    order.push_back(key);
    store[key].assign((const uint8_t *)data, (const uint8_t *)data + size);
    return true;
  };

  // cut at every write: never marked as done
  for (failAt = 0; failAt <= BLOCK_COUNT; failAt++) {
    order.clear();
    store.clear();
    assert(!importLegacy(image, put) && !store.count(IMPORTED_KEY));
  }

  failAt = -1;
  order.clear();
  store.clear();
  assert(importLegacy(image, put));
  assert(order.size() == BLOCK_COUNT + 1 && order.back() == IMPORTED_KEY);
  // the old offsets, frozen
  assert(store["settings"].size() == 164 && !memcmp(store["settings"].data(), image + 32, 164));
  assert(store["touch"].size() == 10 && !memcmp(store["touch"].data(), image + 200, 10));
  assert(store["chip"].size() == 36 && !memcmp(store["chip"].data(), image + 212, 36));
  assert(store["memories"].size() == 1800 && !memcmp(store["memories"].data(), image + 248, 1800));
  for (const BlockInfo &block : BLOCKS) assert(strlen(block.key) <= 15 && block.legacyOffset + block.size <= int(LEGACY_EEPROM_SIZE));

  puts("legacy_eeprom: ok");
  return 0;
}
