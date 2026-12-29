// Host test of include/web_data.h: parsing and validation of everything the web page can send.
// cJSON comes from the Arduino core's headers and the system library:
//   g++ -Wall -I include -I ~/.platformio/packages/framework-arduinoespressif32-libs/esp32/include/json/cJSON
//       tools/test_web_data.cpp src/web_data.cpp -l:libcjson.so.1 -o /tmp/tw && /tmp/tw
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "web_data.h"

static WebStation bank[WEB_SLOTS], again[WEB_SLOTS];

static const char *command(const char *text, WebCommand &c) { return parseCommand(text, strlen(text), c); }
static const char *stations(const std::string &text) { return parseStations(text.data(), text.size(), bank); }
static std::string file(const char *items) {
  return std::string("{\"format\":\"cyd-si473x-stations\",\"version\":1,\"stations\":[") + items + "]}";
}

int main() {
  WebCommand c;
  assert(!command("{\"cmd\":\"tune\",\"value\":106600000}", c) && c.type == CMD_TUNE && c.value == 106600000 && c.band < 0);
  assert(!command("{\"cmd\":\"mode\",\"value\":\"CW-U\"}", c) && c.value == 4);
  assert(command("{\"cmd\":\"mode\",\"value\":\"FM\"}", c));
  assert(command("{\"cmd\":\"volume\",\"value\":64}", c));
  assert(command("{\"cmd\":\"volume\",\"value\":1.5}", c));
  assert(command("{\"cmd\":\"volume\",\"value\":\"3\"}", c));
  assert(command("{\"cmd\":\"nudge\",\"value\":0}", c));
  assert(command("{\"cmd\":\"reboot\"}", c));
  assert(command("{\"cmd\":\"stop\"} x", c) && !command("{\"cmd\":\"stop\"}\n", c));
  assert(command("[1]", c) && command("", c) && command("{", c));

  // a deeply nested body is refused before cJSON recurses over it
  std::string deep(5000, '[');
  assert(command(deep.c_str(), c));

  assert(!stations(file("{\"slot\":1,\"band\":0,\"mode\":\"FM\",\"khz\":106600,\"name\":\"A \\\"quote\\\"  \"},"
                        "{\"slot\":75,\"band\":12,\"mode\":\"LSB\",\"khz\":7175}")));
  assert(bank[0].freq == 10660 && !strcmp(bank[0].name, "A \"quote\"") && bank[74].freq == 7175 && !bank[1].freq);
  char *json = stationsJson(bank);
  memcpy(again, bank, sizeof(bank));
  assert(!parseStations(json, strlen(json), bank) && !memcmp(again, bank, sizeof(bank)));
  free(json);

  // a full bank of the longest names, and what the station by station parsing must not let through
  memset(bank, 0, sizeof(bank));
  for (WebStation &st : bank) st = WebStation{10800, 0, WEB_FM, "\\\\\\\\\\\\\\\\\\\\"};
  json = stationsJson(bank);
  memcpy(again, bank, sizeof(bank));
  assert(strlen(json) < WEB_BODY_MAX && !parseStations(json, strlen(json), bank) && !memcmp(again, bank, sizeof(bank)));
  free(json);
  assert(stations(file("0")) && stations(file("[]")) && stations(file("1,{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":900}")));
  assert(stations("{\"format\":\"cyd-si473x-stations\",\"version\":1,\"x\":[{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":900}],\"stations\":[]}"));
  assert(stations(file("{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":900},")));
  assert(stations(file("{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":900")));

  const char *bad[] = {
    "{\"slot\":0,\"band\":2,\"mode\":\"AM\",\"khz\":1000}",
    "{\"slot\":76,\"band\":2,\"mode\":\"AM\",\"khz\":1000}",
    "{\"slot\":1,\"band\":30,\"mode\":\"AM\",\"khz\":1000}",
    "{\"slot\":1,\"band\":0,\"mode\":\"AM\",\"khz\":100000}",
    "{\"slot\":1,\"band\":2,\"mode\":\"FM\",\"khz\":1000}",
    "{\"slot\":1,\"band\":0,\"mode\":\"FM\",\"khz\":100005}",
    "{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":30001}",
    "{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":1000,\"name\":\"123456789012345678901\"}",
    "{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":1000,\"name\":\"\\u00e9\"}",
    "{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":1000},{\"slot\":1,\"band\":2,\"mode\":\"AM\",\"khz\":900}",
  };
  for (const char *item : bad) assert(stations(file(item)));
  assert(stations("{\"format\":\"cyd-si473x-stations\",\"version\":2,\"stations\":[]}"));
  assert(stations("{\"format\":\"cyd-si473x-settings\",\"version\":1,\"stations\":[]}"));
  assert(stations(std::string(WEB_BODY_MAX + 1, ' ')));

  int slot;
  WebStation station;
  const char *erase = "{\"slot\":3,\"erase\":true}";
  assert(!parseStationEdit(erase, strlen(erase), slot, station) && slot == 2 && !station.freq);

  WebSettings s = {}, t;
  s.band = 0; s.mode = WEB_FM; s.freq = 10390; s.mwStep = 9; s.swStep = 5; s.fmStep = 10; s.manualBfoStep = 25;
  s.attenuator = 1; s.saverMinutes = 10; s.options = 1u << 4 | 1u << 14; s.bfoHz = -700; s.bandBfo[28] = -25;
  s.chipCount = 17; s.chip[0] = 6143;
  json = settingsJson(s);
  assert(!parseSettings(json, strlen(json), t));
  char *second = settingsJson(t);
  assert(!strcmp(json, second) && t.options == s.options && t.bandBfo[28] == -25 && t.chip[0] == 6143);
  // bit 5 would erase the memory bank at the next boot: no file can set it
  assert(!strstr(json, "DefaultMemories") && !(t.options & 1u << 5));
  std::string broken = json;
  broken.replace(broken.find("\"volume\":0"), 10, "\"volume\":99");
  assert(parseSettings(broken.data(), broken.size(), t));
  free(json);
  free(second);

  char ssid[33], password[65];
  auto wifi = [&](const char *text) { return parseWifi(text, strlen(text), ssid, password); };
  assert(!wifi("{\"ssid\":\"home\",\"password\":\"12345678\"}") && !strcmp(ssid, "home"));
  assert(!wifi("{\"ssid\":\"open\",\"password\":\"\"}"));
  assert(wifi("{\"ssid\":\"\",\"password\":\"\"}") && wifi("{\"ssid\":\"a\",\"password\":\"short\"}"));
  assert(wifi("{\"ssid\":\"123456789012345678901234567890123\",\"password\":\"\"}"));

  char host[33] = "old";
  assert(normalizeHostname("My-Radio2.LOCAL", host) && !strcmp(host, "my-radio2"));
  assert(normalizeHostname("a", host) && normalizeHostname("12345678901234567890123456789012.local", host));
  strcpy(host, "old");
  for (const char *name : {"", ".local", "-a", "a-", "a-.local", "a b", "a_b", "a.b", "a.lan", "r\xc3\xa1" "dio",
                           "123456789012345678901234567890123"})
    assert(!normalizeHostname(name, host) && !strcmp(host, "old"));
  auto rename = [&](const char *text) { return parseHostname(text, strlen(text), host); };
  assert(!rename("{\"hostname\":\"Shack.local\"}") && !strcmp(host, "shack"));
  assert(rename("{\"hostname\":\"\"}") && rename("{\"hostname\":1}") && rename("{}") && !strcmp(host, "shack"));
  puts("web_data OK");
}
