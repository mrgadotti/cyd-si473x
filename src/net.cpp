// Wi-Fi, mDNS and the web server, on core 0. Nothing here touches the radio or the storage: requests for them go
// through webSubmit() to the control task.

#include <atomic>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <cJSON.h>
#include <esp_http_server.h>
#include "state.h"  // only for the band names and limits, which are constant
#include "net.h"
#include "netclock.h"
#include "web_data.h"
#include "web_radio.h"

static const char *const DEFAULT_HOSTNAME = "si473x";
static const char *const AP_SSID = "si473x-setup";
static const char *const AP_PASSWORD = "12345678";  // public, documented in README
static const char *const PREFS = "net";  // NVS namespace: on, ssid, pass, host
const uint32_t CONNECT_MS = 15000;       // then the access point opens
const uint32_t LOST_MS = 30000;          // the same, after a working network went away
const uint32_t RETRY_MS = 120000;        // the access point tries the saved network again, if nobody is on it

extern const char PAGE[] asm("_binary_web_index_html_start");

enum NetState { NET_OFF, NET_CONNECTING, NET_ONLINE, NET_AP };

static std::atomic<bool> isWanted{false};
static std::atomic<bool> isAsleep{false}, isParked{false};  // netSleep(), and the task's answer
static std::atomic<uint32_t> reloadAtMs{0};  // the credentials changed, 0: no
static TaskHandle_t netTaskHandle;
static httpd_handle_t server;

static portMUX_TYPE statusMux = portMUX_INITIALIZER_UNLOCKED;
static struct { NetState state; char ssid[33], ip[16]; int8_t rssi; } status;
static struct { char ssid[33]; bool hasPassword; } saved;  // what is in NVS, so the screen does not read it
static char hostname[33];  // DEFAULT_HOSTNAME or NVS, set by netBegin(); under statusMux

//=======================================================================================
// Preferences logs an error for a key that was never written
static String readPref(Preferences &prefs, const char *key) { return prefs.isKey(key) ? prefs.getString(key) : String(); }

//=======================================================================================
static void remember(const String &ssid, const String &password) {
  portENTER_CRITICAL(&statusMux);
  strlcpy(saved.ssid, ssid.c_str(), sizeof(saved.ssid));
  saved.hasPassword = password.length();
  portEXIT_CRITICAL(&statusMux);
}

bool netSavedNetwork(char (&ssid)[33]) {
  portENTER_CRITICAL(&statusMux);
  strcpy(ssid, saved.ssid);
  bool hasPassword = saved.hasPassword;
  portEXIT_CRITICAL(&statusMux);
  return hasPassword;
}

// The one copy of the credentials: the web page and SETUP both write it
void netSaveNetwork(const char *ssid, const char *password, uint32_t delayMs) {
  Preferences prefs;
  prefs.begin(PREFS);
  if (ssid) prefs.putString("ssid", ssid);
  if (password) prefs.putString("pass", password);
  remember(readPref(prefs, "ssid"), readPref(prefs, "pass"));
  reloadAtMs = (millis() + delayMs) | 1;
}

//=======================================================================================
static void rememberHostname(const char *name) {
  portENTER_CRITICAL(&statusMux);
  strlcpy(hostname, name, sizeof(hostname));
  portEXIT_CRITICAL(&statusMux);
}

void netHostname(char (&name)[33]) {
  portENTER_CRITICAL(&statusMux);
  strcpy(name, hostname);
  portEXIT_CRITICAL(&statusMux);
}

void netSaveHostname(const char *name, uint32_t delayMs) {
  char current[33];
  netHostname(current);
  if (!strcmp(name, current)) return;  // nothing to restart
  Preferences prefs;
  prefs.begin(PREFS);
  prefs.putString("host", name);
  rememberHostname(name);
  reloadAtMs = (millis() + delayMs) | 1;
}

//=======================================================================================
static void setStatus(NetState state, const String &ssid, IPAddress ip) {
  //=======================================================================================
  char address[16];
  strlcpy(address, ip.toString().c_str(), sizeof(address));
  portENTER_CRITICAL(&statusMux);
  status.state = state;
  strlcpy(status.ssid, ssid.c_str(), sizeof(status.ssid));
  strcpy(status.ip, address);
  portEXIT_CRITICAL(&statusMux);
}

//=======================================================================================
void netDescribe(char (&lines)[5][40]) {
  //=======================================================================================
  portENTER_CRITICAL(&statusMux);
  auto now = status;
  portEXIT_CRITICAL(&statusMux);
  char ssid[33];
  netSavedNetwork(ssid);
  char host[33];
  netHostname(host);
  for (auto &line : lines) line[0] = 0;
  if (!isWanted) return;
  switch (now.state) {
    case NET_OFF: strcpy(lines[0], "Starting..."); break;
    case NET_CONNECTING:
      strcpy(lines[0], "Connecting...");
      snprintf(lines[1], sizeof(lines[1]), "Network %s", now.ssid);
      break;
    case NET_ONLINE:
      strcpy(lines[0], "Connected");
      snprintf(lines[1], sizeof(lines[1]), "Network %s", now.ssid);
      snprintf(lines[2], sizeof(lines[2]), "IP %s", now.ip);
      snprintf(lines[3], sizeof(lines[3]), "%s.local", host);
      snprintf(lines[4], sizeof(lines[4]), "Signal %d dBm", now.rssi);
      break;
    case NET_AP:
      // the access point opens when the saved network cannot be joined
      strcpy(lines[0], ssid[0] ? "Failed: access point" : "Access point");
      snprintf(lines[1], sizeof(lines[1]), "Network %s", AP_SSID);
      snprintf(lines[2], sizeof(lines[2]), "IP %s", now.ip);
      snprintf(lines[3], sizeof(lines[3]), "%s.local", host);
      snprintf(lines[4], sizeof(lines[4]), "Password %s", AP_PASSWORD);
      break;
  }
}

// ---------------------------------------------------------------------------------------- HTTP

static esp_err_t sendJson(httpd_req_t *r, const char *status, const char *json) {
  httpd_resp_set_status(r, status);
  httpd_resp_set_type(r, "application/json");
  return httpd_resp_sendstr(r, json);
}

static esp_err_t sendError(httpd_req_t *r, const char *status, const char *message) {
  char json[96];  // messages are our own literals: nothing to escape
  snprintf(json, sizeof(json), "{\"error\":\"%s\"}", message);
  return sendJson(r, status, json);
}

// Sends malloc'ed JSON text and frees it.
static esp_err_t sendText(httpd_req_t *r, char *json) {
  if (!json) return sendError(r, "500 Internal Server Error", "out of memory");
  esp_err_t result = sendJson(r, "200 OK", json);
  free(json);
  return result;
}

static esp_err_t sendTree(httpd_req_t *r, cJSON *root) {
  char *json = cJSON_PrintUnformatted(root);
  cJSON_Delete(root);
  return sendText(r, json);
}

// Our names and addresses only: a page elsewhere cannot reach us through a name of its own (DNS rebinding).
// The Origin of a browser request, when there is one, must be this same host (cross-site requests).
static bool isFromOwnPage(httpd_req_t *r) {
  char host[64], origin[80];
  if (httpd_req_get_hdr_value_str(r, "Host", host, sizeof(host)) != ESP_OK) return false;
  esp_err_t found = httpd_req_get_hdr_value_str(r, "Origin", origin, sizeof(origin));
  if (found != ESP_ERR_NOT_FOUND && (found != ESP_OK || strncasecmp(origin, "http://", 7) || strcasecmp(origin + 7, host)))
    return false;
  char *port = strchr(host, ':');
  if (port) {
    if (strcmp(port, ":80")) return false;
    *port = 0;
  }
  char name[33];
  netHostname(name);
  for (const char *suffix : {"", ".local", ".lan", ".home", ".home.arpa"}) {
    if (!strncasecmp(host, name, strlen(name)) && !strcasecmp(host + strlen(name), suffix)) return true;
  }
  return WiFi.localIP().toString() == host || WiFi.softAPIP().toString() == host;
}

static WebRequest *webRequest() {
  static WebRequest *request = new WebRequest();  // once, and only when a client shows up
  return request;
}

// False: the reply is sent, with the reason.
static bool askRadio(httpd_req_t *r, WebOp op) {
  WebRequest *q = webRequest();
  q->op = op;
  if (!webSubmit(*q)) sendError(r, "503 Service Unavailable", "the radio is busy");
  else if (q->error) sendError(r, "409 Conflict", q->error);
  else return true;
  return false;
}

static esp_err_t sendState(httpd_req_t *r) {
  if (!askRadio(r, WEB_STATE)) return ESP_OK;
  const WebRadioState &s = webRequest()->state;
  cJSON *o = cJSON_CreateObject();
  const struct { const char *name; uint32_t value; } numbers[] = {
    {"hz", s.hz},           {"band", s.band},       {"volume", s.volume}, {"agcMode", s.agcMode},
    {"att", s.attenuator},  {"attMax", s.attenuatorMax}, {"rssi", s.rssi}, {"snr", s.snr},
    {"step", s.step},       {"bandwidth", s.bandwidth},
  };
  for (const auto &n : numbers) cJSON_AddNumberToObject(o, n.name, n.value);
  cJSON_AddStringToObject(o, "mode", s.isCw ? "CW-U" : webModeName(s.mode));
  cJSON_AddBoolToObject(o, "muted", s.isMuted);
  cJSON_AddBoolToObject(o, "stereo", s.isStereo);
  cJSON_AddBoolToObject(o, "demo", s.isDemo);
  cJSON_AddBoolToObject(o, "seeking", s.isSeeking);
  cJSON *steps = cJSON_AddArrayToObject(o, "steps");
  for (int i = 0; i < s.stepCount; i++) cJSON_AddItemToArray(steps, cJSON_CreateNumber(s.steps[i]));
  cJSON *filters = cJSON_AddArrayToObject(o, "bandwidths");
  for (int i = 0; i < s.bandwidthCount; i++) cJSON_AddItemToArray(filters, cJSON_CreateString(s.bandwidths[i]));
  cJSON_AddStringToObject(o, "rdsName", s.rdsName);
  cJSON_AddStringToObject(o, "rdsText", s.rdsText);
  return sendTree(r, o);
}

static esp_err_t sendBands(httpd_req_t *r) {
  cJSON *list = cJSON_CreateArray();
  for (int i = 0; i <= LAST_BAND_INDEX; i++) {
    cJSON *band = cJSON_CreateObject();
    int unit = i == 0 ? 10 : 1;  // kHz
    cJSON_AddStringToObject(band, "name", g_bands[i].bandName);
    cJSON_AddNumberToObject(band, "min", (i == 0 ? 6400 : g_bands[i].minimumFreq) * unit);
    cJSON_AddNumberToObject(band, "max", g_bands[i].maximumFreq * unit);
    cJSON_AddItemToArray(list, band);
  }
  return sendTree(r, list);
}

// The saved network name, never its password.
static esp_err_t sendWifi(httpd_req_t *r) {
  Preferences prefs;
  prefs.begin(PREFS);
  cJSON *o = cJSON_CreateObject();
  cJSON_AddStringToObject(o, "ssid", readPref(prefs, "ssid").c_str());
  portENTER_CRITICAL(&statusMux);
  auto now = status;
  portEXIT_CRITICAL(&statusMux);
  char host[33];
  netHostname(host);
  cJSON_AddStringToObject(o, "hostname", host);
  cJSON_AddStringToObject(o, "mode", now.state == NET_AP ? "ap" : now.state == NET_ONLINE ? "online" : "connecting");
  cJSON_AddStringToObject(o, "ip", now.ip);
  return sendTree(r, o);
}

static esp_err_t sendScan(httpd_req_t *r) {
  int found = WiFi.scanNetworks();  // a few seconds: only this task waits
  cJSON *list = cJSON_CreateArray();
  for (int i = 0; i < found && cJSON_GetArraySize(list) < 20; i++) {
    String name = WiFi.SSID(i);
    bool isListed = !name.length();
    for (int j = 0; j < i && !isListed; j++) isListed = WiFi.SSID(j) == name;
    if (isListed) continue;
    cJSON *network = cJSON_CreateObject();
    cJSON_AddStringToObject(network, "ssid", name.c_str());
    cJSON_AddNumberToObject(network, "rssi", WiFi.RSSI(i));
    cJSON_AddBoolToObject(network, "open", WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
    cJSON_AddItemToArray(list, network);
  }
  WiFi.scanDelete();
  if (found < 0) {
    cJSON_Delete(list);
    return sendError(r, "503 Service Unavailable", "could not scan, try again");
  }
  return sendTree(r, list);
}

static esp_err_t handleGet(httpd_req_t *r) {
  if (!isFromOwnPage(r)) return sendError(r, "403 Forbidden", "unknown host or origin");
  httpd_resp_set_hdr(r, "Cache-Control", "no-store");
  httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
  const char *path = r->uri;
  if (!strcmp(path, "/") || !strncmp(path, "/?", 2)) {
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(r, "Content-Security-Policy",
                       "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; "
                       "img-src data:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'");
    return httpd_resp_sendstr(r, PAGE);
  }
  if (!strcmp(path, "/api/state")) return sendState(r);
  if (!strcmp(path, "/api/bands")) return sendBands(r);
  if (!strcmp(path, "/api/wifi")) return sendWifi(r);
  if (!strcmp(path, "/api/scan")) return sendScan(r);
  if (!strcmp(path, "/api/stations")) return askRadio(r, WEB_STATIONS) ? sendText(r, stationsJson(webRequest()->bank)) : ESP_OK;
  if (!strcmp(path, "/api/settings")) return askRadio(r, WEB_SETTINGS) ? sendText(r, settingsJson(webRequest()->settings)) : ESP_OK;
  return sendError(r, "404 Not Found", "not found");
}

static esp_err_t handlePostBody(httpd_req_t *r, const char *body, size_t length) {
  WebRequest *q = webRequest();
  const char *path = r->uri, *error = nullptr;
  WebOp op;
  if (!strcmp(path, "/api/command")) {
    op = WEB_COMMAND;
    error = parseCommand(body, length, q->command);
  } else if (!strcmp(path, "/api/station")) {
    op = WEB_STATION_EDIT;
    error = parseStationEdit(body, length, q->slot, q->station);
  } else if (!strcmp(path, "/api/stations")) {
    op = WEB_STATIONS_IMPORT;
    error = parseStations(body, length, q->bank);
  } else if (!strcmp(path, "/api/settings")) {
    op = WEB_SETTINGS_IMPORT;
    error = parseSettings(body, length, q->settings);
  } else if (!strcmp(path, "/api/wifi")) {
    char ssid[33], password[65];
    error = parseWifi(body, length, ssid, password);
    if (error) return sendError(r, "400 Bad Request", error);
    netSaveNetwork(ssid, password, 1500);  // after this reply has left
    return sendJson(r, "200 OK", "{\"ok\":true}");
  } else if (!strcmp(path, "/api/hostname")) {
    char host[33];
    error = parseHostname(body, length, host);
    if (error) return sendError(r, "400 Bad Request", error);
    netSaveHostname(host, 1500);  // after this reply has left
    return sendJson(r, "200 OK", "{\"ok\":true}");
  } else return sendError(r, "404 Not Found", "not found");
  if (error) return sendError(r, "400 Bad Request", error);
  return askRadio(r, op) ? sendJson(r, "200 OK", "{\"ok\":true}") : ESP_OK;
}

static esp_err_t handlePost(httpd_req_t *r) {
  char type[40] = "";
  httpd_req_get_hdr_value_str(r, "Content-Type", type, sizeof(type));
  // ESP_FAIL closes the connection: the unread body must not be taken for the next request
  if (!isFromOwnPage(r)) {
    sendError(r, "403 Forbidden", "unknown host or origin");
    return ESP_FAIL;
  }
  // a form on another site cannot send this type without asking first, and we never allow it
  if (strncasecmp(type, "application/json", 16)) {
    sendError(r, "415 Unsupported Media Type", "send application/json");
    return ESP_FAIL;
  }
  if (!r->content_len || r->content_len > WEB_BODY_MAX) {
    sendError(r, "413 Content Too Large", "file is too large or empty");
    return ESP_FAIL;
  }
  char *body = (char *)malloc(r->content_len);
  if (!body) {
    sendError(r, "500 Internal Server Error", "out of memory");
    return ESP_FAIL;
  }
  size_t received = 0;
  for (uint32_t startMs = millis(); received < r->content_len && millis() - startMs < 10000;) {
    int count = httpd_req_recv(r, body + received, r->content_len - received);
    if (count <= 0) break;
    received += count;
  }
  esp_err_t result = received == r->content_len ? handlePostBody(r, body, received) : ESP_FAIL;
  free(body);
  return result;
}

static void startServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.core_id = 0;
  config.task_priority = 1;
  config.stack_size = 8192;
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  config.recv_wait_timeout = 3;
  config.send_wait_timeout = 3;
  config.uri_match_fn = httpd_uri_match_wildcard;
  if (httpd_start(&server, &config) != ESP_OK) {
    server = nullptr;
    Serial.println("web server did not start");
    return;
  }
  httpd_uri_t get = {}, post = {};
  get.uri = post.uri = "/*";
  get.method = HTTP_GET;
  get.handler = handleGet;
  post.method = HTTP_POST;
  post.handler = handlePost;
  httpd_register_uri_handler(server, &get);
  httpd_register_uri_handler(server, &post);
}

// ---------------------------------------------------------------------------------------- Wi-Fi

static void startNames() {
  if (!server) startServer();
  MDNS.end();
  char name[33];
  netHostname(name);
  if (MDNS.begin(name)) MDNS.addService("http", "tcp", 80);
}

static void radioOff() {
  clockStop();
  MDNS.end();
  WiFi.mode(WIFI_OFF);
}

static void netTask(void *) {
  NetState state = NET_OFF;
  uint32_t sinceMs = 0, lastUpMs = 0;
  String ssid, password;
  WiFi.persistent(false);  // the credentials are ours, in one place
  auto startAccessPoint = [&]() {
    radioOff();
    WiFi.mode(WIFI_AP_STA);  // the station side only scans
    if (!WiFi.softAP(AP_SSID, AP_PASSWORD)) Serial.println("access point did not start");
    state = NET_AP;
    sinceMs = millis();
    setStatus(state, ssid, WiFi.softAPIP());
    startNames();
    Serial.println("Wi-Fi: access point " + String(AP_SSID));
  };
  auto connect = [&]() {
    radioOff();
    char name[33];
    netHostname(name);
    WiFi.setHostname(name);  // the DHCP name; shortcut: the core keeps 31 characters of it
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), password.c_str());
    state = NET_CONNECTING;
    sinceMs = millis();
    setStatus(state, ssid, IPAddress());
    Serial.println("Wi-Fi: connecting");
  };
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(200));
    if (!isWanted || isAsleep) {
      if (state == NET_OFF) {
        isParked = isAsleep.load();
        continue;
      }
      if (server) httpd_stop(server);
      server = nullptr;
      radioOff();
      state = NET_OFF;
      setStatus(state, "", IPAddress());
      Serial.println("Wi-Fi: off");
      continue;
    }
    uint32_t reloadAt = reloadAtMs;
    bool shouldReload = reloadAt && int32_t(millis() - reloadAt) >= 0;
    if (state == NET_OFF || shouldReload) {
      reloadAtMs = 0;
      Preferences prefs;
      prefs.begin(PREFS);
      ssid = readPref(prefs, "ssid");
      password = readPref(prefs, "pass");
      if (ssid.length()) connect(); else startAccessPoint();
      continue;
    }
    bool isConnected = state != NET_AP && WiFi.status() == WL_CONNECTED;
    if (isConnected) status.rssi = WiFi.RSSI();  // one byte, no lock
    if (isConnected) {
      lastUpMs = millis();
      if (state != NET_ONLINE) {
        state = NET_ONLINE;
        setStatus(state, ssid, WiFi.localIP());
        startNames();
        clockStart();
        Serial.println("Wi-Fi: connected, " + WiFi.localIP().toString());
      }
    } else if ((state == NET_CONNECTING && millis() - sinceMs > CONNECT_MS) ||
               (state == NET_ONLINE && millis() - lastUpMs > LOST_MS)) {
      startAccessPoint();
    } else if (state == NET_AP && ssid.length() && millis() - sinceMs > RETRY_MS) {
      if (WiFi.softAPgetStationNum()) sinceMs = millis(); else connect();
    }
  }
}

static void startTask() {
  if (netTaskHandle) return;
  xTaskCreatePinnedToCore(netTask, "net", 4096, nullptr, 1, &netTaskHandle, 0);
}

bool netEnabled() { return isWanted; }

void netBegin() {
  Preferences prefs;
  prefs.begin(PREFS);
  isWanted = prefs.getBool("on", false);
  remember(readPref(prefs, "ssid"), readPref(prefs, "pass"));
  char name[33];
  rememberHostname(normalizeHostname(readPref(prefs, "host").c_str(), name) ? name : DEFAULT_HOSTNAME);
  if (isWanted) startTask();
}

void netSetEnabled(bool enabled) {
  if (enabled == isWanted) return;
  Preferences prefs;
  prefs.begin(PREFS);
  prefs.putBool("on", enabled);
  isWanted = enabled;
  if (enabled) startTask();
}

bool netSleep(bool asleep) {
  if (asleep != isAsleep) isParked = false;
  isAsleep = asleep;
  return !asleep || !netTaskHandle || isParked;
}

void netForget() {
  Preferences prefs;
  prefs.begin(PREFS);
  prefs.clear();
  remember("", "");
  rememberHostname(DEFAULT_HOSTNAME);
  isWanted = false;
}

#ifdef UI_TEST
// Loopback client: exercises the real server, checks included, without any other machine on the network.
static void sendTestRequest(const char *request) {  // its locals are gone before the task is
  WiFiClient client;
  String reply;
  if (server && client.connect(IPAddress(127, 0, 0, 1), 80)) {
    client.print(request);
    int expected = 0;  // length of the whole reply, once its headers are in
    for (uint32_t lastMs = millis(); millis() - lastMs < 10000 && (!expected || int(reply.length()) < expected);) {
      while (client.available()) {
        reply += char(client.read());
        lastMs = millis();
      }
      int end = reply.indexOf("\r\n\r\n"), at = reply.indexOf("Content-Length: ");
      if (!expected && end > 0 && at > 0) expected = end + 4 + reply.substring(at + 16).toInt();
      if (!client.connected() && !client.available()) break;
      vTaskDelay(1);
    }
    client.stop();
  }
  Serial.printf("REPLY %u\n", unsigned(reply.length()));
  Serial.print(reply);
  Serial.print("\nEND\n");
}

static void testClient(void *argument) {
  sendTestRequest((char *)argument);
  free(argument);
  vTaskDelete(nullptr);
}

void netTestRequest(const char *request) {
  xTaskCreatePinnedToCore(testClient, "webtest", 4096, strdup(request), 1, nullptr, 0);
}
#endif
