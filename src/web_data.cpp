#include "web_data.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <cJSON.h>

static const char *const STATIONS_FORMAT = "cyd-si473x-stations";
static const char *const SETTINGS_FORMAT = "cyd-si473x-settings";
static const int FORMAT_VERSION = 1;
static const char *const MODE_NAMES[] = {"FM", "LSB", "USB", "AM"};

const char *webModeName(uint8_t mode) { return mode <= WEB_AM ? MODE_NAMES[mode] : "USB"; }  // 4: CW is USB

static int modeFromName(const char *name) {
  for (int i = 0; i <= WEB_AM; i++)
    if (!strcmp(name, MODE_NAMES[i])) return i;
  return -1;
}

// cJSON recurses once per level, and the caller's stack is small: deeper than our formats is refused unparsed.
static cJSON *parseDocument(const char *body, size_t length) {
  if (!length || length > WEB_BODY_MAX || memchr(body, 0, length)) return nullptr;
  int depth = 0;
  bool isString = false;
  for (size_t i = 0; i < length; i++) {
    char c = body[i];
    if (isString) {
      if (c == '\\') i++;
      else if (c == '"') isString = false;
    } else if (c == '"') isString = true;
    else if (c == '{' || c == '[') {
      if (++depth > 4) return nullptr;
    } else if (c == '}' || c == ']') depth--;
  }
  const char *end = nullptr;
  cJSON *root = cJSON_ParseWithLengthOpts(body, length, &end, 0);
  while (root && end < body + length && strchr(" \t\r\n", *end)) end++;
  if (root && (end != body + length || !cJSON_IsObject(root))) {
    cJSON_Delete(root);
    return nullptr;
  }
  return root;
}

static const cJSON *member(const cJSON *object, const char *name) { return cJSON_GetObjectItemCaseSensitive(object, name); }

static bool integerIn(const cJSON *item, int32_t low, int32_t high, int32_t &out) {
  if (!cJSON_IsNumber(item)) return false;
  double value = item->valuedouble;
  if (!(value >= low && value <= high) || value != floor(value)) return false;
  out = int32_t(value);
  return true;
}

template <class T> static bool readInt(const cJSON *object, const char *name, int32_t low, int32_t high, T &out) {
  int32_t value;
  if (!integerIn(member(object, name), low, high, value)) return false;
  out = T(value);
  return true;
}

static bool readBool(const cJSON *object, const char *name, bool &out) {
  const cJSON *item = member(object, name);
  if (!cJSON_IsBool(item)) return false;
  out = cJSON_IsTrue(item);
  return true;
}

static const char *textOf(const cJSON *object, const char *name) {
  const cJSON *item = member(object, name);
  return cJSON_IsString(item) ? item->valuestring : nullptr;
}

// band, mode and khz of a station or of the settings
static const char *readTuning(const cJSON *object, int32_t lowestKHz, uint8_t &band, uint8_t &mode, uint16_t &freq) {
  if (!readInt(object, "band", 0, WEB_BANDS - 1, band)) return "bad band";
  const char *name = textOf(object, "mode");
  int found = name ? modeFromName(name) : -1;
  if (found < 0 || (band == 0) != (found == WEB_FM)) return "bad mode";
  mode = found;
  int32_t kHz;
  if (band == 0) {
    if (!integerIn(member(object, "khz"), 64000, 108000, kHz) || kHz % 10) return "bad FM frequency";
    freq = kHz / 10;
  } else {
    if (!integerIn(member(object, "khz"), lowestKHz, 30000, kHz)) return "bad frequency";
    freq = kHz;
  }
  return nullptr;
}

static const char *readStation(const cJSON *object, int &slot, WebStation &station) {
  if (!cJSON_IsObject(object)) return "bad station";
  if (!readInt(object, "slot", 1, WEB_SLOTS, slot)) return "bad slot";
  slot--;
  station = WebStation();
  // 153 kHz: the lowest frequency the firmware takes for a used slot
  if (const char *error = readTuning(object, 153, station.band, station.mode, station.freq)) return error;
  const cJSON *item = member(object, "name");
  if (!item) return nullptr;
  if (!cJSON_IsString(item) || strlen(item->valuestring) > WEB_NAME) return "bad name (20 characters at most)";
  for (const char *c = item->valuestring; *c; c++)
    if (*c < 32 || *c > 126) return "bad name (plain ASCII only)";
  strcpy(station.name, item->valuestring);
  for (int i = int(strlen(station.name)) - 1; i >= 0 && station.name[i] == ' '; i--) station.name[i] = 0;
  return nullptr;
}

static const char *checkFormat(const cJSON *root, const char *format) {
  const char *name = textOf(root, "format");
  if (!name || strcmp(name, format)) return "not a file of this kind";
  int32_t version;
  if (!integerIn(member(root, "version"), FORMAT_VERSION, FORMAT_VERSION, version)) return "unsupported file version";
  return nullptr;
}

// Runs `read` on the parsed document and frees it.
template <class F> static const char *withDocument(const char *body, size_t length, F read) {
  cJSON *root = parseDocument(body, length);
  if (!root) return "not valid JSON";
  const char *error = read(root);
  cJSON_Delete(root);
  return error;
}

const char *parseCommand(const char *body, size_t length, WebCommand &command) {
  return withDocument(body, length, [&](const cJSON *root) -> const char * {
    static const struct { const char *name; WebCommandType type; int32_t low, high; } COMMANDS[] = {
      {"tune", CMD_TUNE, 150000, 108000000}, {"nudge", CMD_NUDGE, -1, 1},   {"band", CMD_BAND, 0, WEB_BANDS - 1},
      {"mode", CMD_MODE, 0, 0},              {"step", CMD_STEP, 1, 1000},   {"bandwidth", CMD_BANDWIDTH, 0, 6},
      {"volume", CMD_VOLUME, 0, 63},         {"mute", CMD_MUTE, 0, 1},      {"agc", CMD_AGC, 0, 1},
      {"att", CMD_ATTENUATOR, 1, 37},        {"seek", CMD_SEEK, -1, 1},     {"stop", CMD_STOP, 0, 0},
    };
    const char *name = textOf(root, "cmd");
    if (!name) return "no command";
    for (const auto &entry : COMMANDS) {
      if (strcmp(name, entry.name)) continue;
      command = WebCommand{entry.type, 0, -1, -1};
      if (entry.type == CMD_STOP) return nullptr;
      if (entry.type == CMD_MODE) {
        const char *mode = textOf(root, "value");
        if (mode && !strcmp(mode, "CW-U")) command.value = 4;
        else if (mode && modeFromName(mode) > WEB_FM) command.value = modeFromName(mode);
        else return "bad mode";
        return nullptr;
      }
      if (!readInt(root, "value", entry.low, entry.high, command.value)) return "bad value";
      if ((entry.type == CMD_NUDGE || entry.type == CMD_SEEK) && !command.value) return "bad value";
      if (entry.type == CMD_TUNE) {
        if (member(root, "band") && !readInt(root, "band", 0, WEB_BANDS - 1, command.band)) return "bad band";
        if (member(root, "mode")) {
          const char *mode = textOf(root, "mode");
          if (!mode || modeFromName(mode) < 0) return "bad mode";
          command.mode = modeFromName(mode);
        }
      }
      return nullptr;
    }
    return "unknown command";
  });
}

const char *parseStationEdit(const char *body, size_t length, int &slot, WebStation &station) {
  return withDocument(body, length, [&](const cJSON *root) -> const char * {
    if (cJSON_IsTrue(member(root, "erase"))) {
      if (!readInt(root, "slot", 1, WEB_SLOTS, slot)) return "bad slot";
      slot--;
      station = WebStation();
      return nullptr;
    }
    return readStation(root, slot, station);
  });
}

// A station list is parsed one station at a time: as one cJSON tree a full bank needs over 30 kB, more than the
// radio can spare with Wi-Fi on. Each station object is parsed alone and replaced by a 0 in a copy of the file,
// whose remaining frame is then checked.
static const char *readEachStation(char *text, size_t length, WebStation (&bank)[WEB_SLOTS], int &count) {
  int depth = 0;
  bool isString = false;
  size_t start = 0;
  for (size_t i = 0; i < length; i++) {
    char c = text[i];
    if (isString) {
      if (c == '\\') i++;
      else if (c == '"') isString = false;
    } else if (c == '"') isString = true;
    else if (c == '{' || c == '[') {
      if (++depth == 3 && c == '{') start = i;
    } else if (c == '}' || c == ']') {
      if (depth-- != 3 || c != '}' || !start) continue;
      int slot;
      WebStation station;
      const char *error = withDocument(text + start, i + 1 - start,
                                       [&](const cJSON *item) { return readStation(item, slot, station); });
      if (error) return error;
      if (bank[slot].freq) return "a slot is listed twice";
      bank[slot] = station;
      count++;
      text[start] = '0';
      memset(text + start + 1, ' ', i - start);
      start = 0;
    }
  }
  return nullptr;
}

const char *parseStations(const char *body, size_t length, WebStation (&bank)[WEB_SLOTS]) {
  if (!length || length > WEB_BODY_MAX || memchr(body, 0, length)) return "not valid JSON";
  char *text = (char *)malloc(length);
  if (!text) return "out of memory";
  memcpy(text, body, length);
  memset(bank, 0, sizeof(bank));
  int count = 0;
  const char *error = readEachStation(text, length, bank, count);
  if (!error)
    error = withDocument(text, length, [&](const cJSON *root) -> const char * {
      if (const char *wrong = checkFormat(root, STATIONS_FORMAT)) return wrong;
      const cJSON *list = member(root, "stations"), *item;
      if (!cJSON_IsArray(list)) return "no station list";
      cJSON_ArrayForEach(item, list)
        if (!cJSON_IsNumber(item)) return "bad station";
      return cJSON_GetArraySize(list) == count ? nullptr : "bad station";
    });
  free(text);
  return error;
}

const char *parseSettings(const char *body, size_t length, WebSettings &s) {
  return withDocument(body, length, [&](const cJSON *root) -> const char * {
    if (const char *error = checkFormat(root, SETTINGS_FORMAT)) return error;
    const cJSON *o = member(root, "settings");
    if (!cJSON_IsObject(o)) return "no settings";
    s = WebSettings();
    // 150 kHz: the low end of LW
    if (const char *error = readTuning(o, 150, s.band, s.mode, s.freq)) return error;
    auto isAmStep = [](uint8_t step) { return step == 1 || step == 5 || step == 9 || step == 10; };
    if (!readInt(o, "ssbBandwidth", 0, 5, s.ssbBandwidth) || !readInt(o, "amBandwidth", 0, 6, s.amBandwidth) ||
        !readInt(o, "fmBandwidth", 0, 4, s.fmBandwidth)) return "bad bandwidth";
    if (!readInt(o, "mwStep", 1, 10, s.mwStep) || !isAmStep(s.mwStep) || !readInt(o, "swStep", 1, 10, s.swStep) ||
        !isAmStep(s.swStep) || !readInt(o, "fmStep", 1, 10, s.fmStep) || (s.fmStep != 1 && s.fmStep != 10)) return "bad step";
    if (!readInt(o, "bfoHz", -16700, 16700, s.bfoHz) || !readInt(o, "manualBfoHz", -999, 999, s.manualBfoHz) ||
        !readInt(o, "manualBfoStep", 1, 25, s.manualBfoStep) ||
        (s.manualBfoStep != 1 && s.manualBfoStep != 10 && s.manualBfoStep != 25)) return "bad BFO";
    if (!readInt(o, "agcMode", 0, 2, s.agcMode) || !readInt(o, "attenuator", 1, 37, s.attenuator)) return "bad AGC";
    if (!readInt(o, "volume", 0, 63, s.volume)) return "bad volume";
    if (!readInt(o, "squelch", 0, 50, s.squelch)) return "bad squelch";
    if (!readInt(o, "backlight", 0, 256, s.backlight)) return "bad backlight";
    if (!readInt(o, "preset", 0, 255, s.preset)) return "bad preset";
    if (!readInt(o, "saverMinutes", 1, 60, s.saverMinutes)) return "bad screen saver time";
    if (!readInt(o, "scanScale", 0, 255, s.scanScale)) return "bad scope scale";
    if (!readBool(o, "rds", s.isRdsEnabled)) return "bad RDS flag";
    for (const WebOption &option : WEB_OPTIONS) {
      bool isSet;
      if (!readBool(o, option.name, isSet)) return "missing option";
      s.options |= uint16_t(isSet) << option.bit;
    }
    const cJSON *bfos = member(o, "bandBfo");
    if (cJSON_GetArraySize(bfos) != WEB_BAND_BFOS || !cJSON_IsArray(bfos)) return "bad band BFO list";
    for (int i = 0; i < WEB_BAND_BFOS; i++) {
      int32_t value;
      if (!integerIn(cJSON_GetArrayItem(bfos, i), -999, 999, value)) return "bad band BFO";
      s.bandBfo[i] = value;
    }
    const cJSON *chip = member(root, "chip");
    int count = cJSON_GetArraySize(chip);
    if (!cJSON_IsArray(chip) || count > WEB_CHIP_MAX) return "bad chip options";
    for (int i = 0; i < count; i++) {
      int32_t value;
      if (!integerIn(cJSON_GetArrayItem(chip, i), 0, 6143, value)) return "bad chip option";
      s.chip[i] = value;
    }
    s.chipCount = count;
    return nullptr;
  });
}

const char *parseWifi(const char *body, size_t length, char (&ssid)[33], char (&password)[65]) {
  return withDocument(body, length, [&](const cJSON *root) -> const char * {
    const char *name = textOf(root, "ssid"), *secret = textOf(root, "password");
    if (!name || !*name || strlen(name) > 32) return "network name: 1 to 32 characters";
    size_t size = secret ? strlen(secret) : 0;
    if (!secret || (size && size < 8) || size > 64) return "password: empty, or 8 to 63 characters";
    if (size == 64 && strspn(secret, "0123456789abcdefABCDEF") != 64) return "a 64 character key must be hexadecimal";
    strcpy(ssid, name);
    strcpy(password, secret);
    return nullptr;
  });
}

bool normalizeHostname(const char *text, char (&host)[33]) {
  size_t size = strlen(text);
  if (size > 6 && !strcasecmp(text + size - 6, ".local")) size -= 6;
  if (!size || size > 32 || text[0] == '-' || text[size - 1] == '-') return false;
  char name[33] = {};
  for (size_t i = 0; i < size; i++) {
    char c = text[i];
    if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    name[i] = c;
  }
  strcpy(host, name);
  return true;
}

const char *parseHostname(const char *body, size_t length, char (&host)[33]) {
  return withDocument(body, length, [&](const cJSON *root) -> const char * {
    const char *name = textOf(root, "hostname");
    if (!name || !normalizeHostname(name, host)) return "name: 1 to 32 letters, digits or hyphens, none at the ends";
    return nullptr;
  });
}

static cJSON *newFile(const char *format) {
  cJSON *root = cJSON_CreateObject();
  cJSON_AddStringToObject(root, "format", format);
  cJSON_AddNumberToObject(root, "version", FORMAT_VERSION);
  return root;
}

static void addTuning(cJSON *object, uint8_t band, uint8_t mode, uint16_t freq) {
  cJSON_AddNumberToObject(object, "band", band);
  cJSON_AddStringToObject(object, "mode", webModeName(mode));
  cJSON_AddNumberToObject(object, "khz", band == 0 ? freq * 10 : freq);
}

static char *print(cJSON *root) {
  char *text = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  return text;
}

// Written by hand, into one buffer: see readEachStation().
char *stationsJson(const WebStation (&bank)[WEB_SLOTS]) {
  const size_t LINE = 128;  // the longest station: every character of its name escaped
  size_t size = 96 + WEB_SLOTS * LINE, used;
  char *json = (char *)malloc(size);
  if (!json) return nullptr;
  used = snprintf(json, size, "{\"format\":\"%s\",\"version\":%d,\"stations\":[", STATIONS_FORMAT, FORMAT_VERSION);
  bool isFirst = true;
  for (int i = 0; i < WEB_SLOTS; i++) {
    const WebStation &s = bank[i];
    if (!s.freq) continue;
    char name[2 * WEB_NAME + 1], *to = name;
    for (const char *c = s.name; *c; c++) {  // printable ASCII: only these two need escaping
      if (*c == '"' || *c == '\\') *to++ = '\\';
      *to++ = *c;
    }
    *to = 0;
    used += snprintf(json + used, size - used, "%s{\"slot\":%d,\"band\":%u,\"mode\":\"%s\",\"khz\":%u,\"name\":\"%s\"}",
                     isFirst ? "" : ",", i + 1, s.band, webModeName(s.mode), s.band == 0 ? s.freq * 10u : unsigned(s.freq), name);
    isFirst = false;
  }
  snprintf(json + used, size - used, "]}");
  return json;
}

char *settingsJson(const WebSettings &s) {
  cJSON *root = newFile(SETTINGS_FORMAT);
  cJSON *o = cJSON_AddObjectToObject(root, "settings");
  addTuning(o, s.band, s.mode, s.freq);
  const struct { const char *name; int value; } numbers[] = {
    {"ssbBandwidth", s.ssbBandwidth}, {"amBandwidth", s.amBandwidth}, {"fmBandwidth", s.fmBandwidth},
    {"mwStep", s.mwStep},             {"swStep", s.swStep},           {"fmStep", s.fmStep},
    {"bfoHz", s.bfoHz},               {"manualBfoHz", s.manualBfoHz}, {"manualBfoStep", s.manualBfoStep},
    {"agcMode", s.agcMode},           {"attenuator", s.attenuator},   {"volume", s.volume},
    {"squelch", s.squelch},           {"backlight", s.backlight},     {"preset", s.preset},
    {"saverMinutes", s.saverMinutes}, {"scanScale", s.scanScale},
  };
  for (const auto &number : numbers) cJSON_AddNumberToObject(o, number.name, number.value);
  cJSON_AddBoolToObject(o, "rds", s.isRdsEnabled);
  for (const WebOption &option : WEB_OPTIONS) cJSON_AddBoolToObject(o, option.name, s.options >> option.bit & 1);
  cJSON *bfos = cJSON_AddArrayToObject(o, "bandBfo");
  for (int16_t value : s.bandBfo) cJSON_AddItemToArray(bfos, cJSON_CreateNumber(value));
  cJSON *chip = cJSON_AddArrayToObject(root, "chip");
  for (int i = 0; i < s.chipCount; i++) cJSON_AddItemToArray(chip, cJSON_CreateNumber(s.chip[i]));
  return print(root);
}
