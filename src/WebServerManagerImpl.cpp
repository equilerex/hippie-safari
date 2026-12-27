#include <Arduino.h>
#include <WiFi.h>
#include <SD.h>
#include "WebServerManagerImpl.h"
#include "WelcomePage.h"
#include "../include/Config.h"

// Open on purpose: visitors may look at the dashboard. They can change volume and speed, and set the clock.
// Changing files needs a password (FileRoutes).
static const char* WIFI_AP_SSID = "hippySafari";
// Phones rejoin by themselves and hold a place. The default of 4 could lock the owner out.
static const int WIFI_MAX_PHONES = 8;

bool WebServerManagerImpl::initialize() {
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(WIFI_AP_SSID, nullptr, 1, 0, WIFI_MAX_PHONES)) {
    snprintf(lastError, sizeof(lastError), "softAP() failed");
    return false;
  }

  Serial.print("[WEB] AP started, SSID=");
  Serial.print(WIFI_AP_SSID);
  Serial.print(" IP=");
  Serial.println(WiFi.softAPIP());

  // Every name leads to the box. Phones look up a test address after joining, get
  // the welcome page instead and open it.
  nameServer.start(53, "*", WiFi.softAPIP());
  server.on("/welcome", HTTP_GET, [this]() { server.send(200, "text/html", WELCOME_PAGE); });
  server.on("/", HTTP_GET, [this]() { handleRoot(); });
  server.on("/logs/list", HTTP_GET, [this]() { handleLogList(); });
  // Every clip on the card, for the dashboard. Missing after a change of the card until the next start
  server.on("/clip-list", HTTP_GET, [this]() { serveCardFile(PATH_CLIP_LIST); });
  server.on("/health", HTTP_GET, [this]() {
    std::string json = healthProvider ? healthProvider() : "{}";
    server.send(200, "application/json", json.c_str());
  });
  server.on("/clock", HTTP_GET, [this]() { sendClock(); });
  server.on("/clock", HTTP_POST, [this]() { handleClockChange(); });
  fileRoutes.begin();
  server.onNotFound([this]() { handleFile(); });

  server.begin();
  Serial.println("[WEB] HTTP server started on port 80");
  return true;
}

void WebServerManagerImpl::update() {
  nameServer.processNextRequest();
  server.handleClient();
}

const char* WebServerManagerImpl::getLastError() const {
  return lastError;
}

static const char* mimeTypeFor(const String& name) {
  if (name.endsWith(".html")) return "text/html";
  if (name.endsWith(".js")) return "application/javascript";
  if (name.endsWith(".json")) return "application/json";
  if (name.endsWith(".webp")) return "image/webp";
  return "text/plain";
}

// The compressed copy beside a file, if it was made from this version: its last 4 bytes hold the
// size of the original
static File openCompressed(const String& path, size_t originalSize) {
  if (!SD.exists(path + ".gz")) return File();
  File packed = SD.open(path + ".gz");
  uint8_t end[4];
  if (!packed || packed.size() < 18 || !packed.seek(packed.size() - 4) || packed.read(end, 4) != 4) return File();
  uint32_t size = end[0] | end[1] << 8 | end[2] << 16 | (uint32_t)end[3] << 24;
  if (size != originalSize || !packed.seek(0)) return File();
  return packed;
}

void WebServerManagerImpl::serveLogsFile(const char* name) {
  serveCardFile(String(PATH_LOGS_ROOT) + "/" + name);
}

void WebServerManagerImpl::serveCardFile(const String& path) {
  if (!SD.exists(path)) {
    server.send(404, "text/plain", "Not found");
    return;
  }
  File f = SD.open(path);
  if (!f) {
    server.send(500, "text/plain", "Failed to open file");
    return;
  }
  if ((path.endsWith(".html") || path.endsWith(".js")) && server.header("Accept-Encoding").indexOf("gzip") >= 0) {
    if (File packed = openCompressed(path, f.size())) {
      f.close();
      f = packed;
      server.sendHeader("Content-Encoding", "gzip");
    }
  }
  // A ?v= address changes with the file, so phones keep it. The page and logs are always fresh.
  server.sendHeader("Cache-Control", server.hasArg("v") ? "public, max-age=31536000, immutable" : "no-cache");
  server.setContentLength(f.size());
  server.send(200, mimeTypeFor(path), "");
  WiFiClient client = server.client();
  static uint8_t piece[1024];  // About 12 ms of card reading at 1 MHz
  while (client.connected()) {
    size_t length = f.read(piece, sizeof(piece));
    if (length == 0 || !sendToPhone(client, piece, length, keepPlaying)) break;
    if (keepPlaying) keepPlaying();
  }
  f.close();
}

void WebServerManagerImpl::addPercentSetting(const char* path, uint8_t lowest, uint8_t highest, uint8_t& value,
                                             std::function<void()> changed) {
  auto answer = [this, &value]() { server.send(200, "application/json", "{\"percent\":" + String(value) + "}"); };
  server.on(path, HTTP_GET, answer);
  server.on(path, HTTP_POST, [this, lowest, highest, &value, changed, answer]() {
    long percent = server.arg("percent").toInt();  // 0 when missing or not a number
    if (percent < lowest || percent > highest) {
      server.send(400, "application/json", "{\"error\":\"percent must be " + String(lowest) + " to " + String(highest) + "\"}");
      return;
    }
    if (percent != value) {
      value = percent;
      changed();
    }
    answer();
  });
}

void WebServerManagerImpl::sendClock() {
  server.send(200, "application/json", "{\"ts\":" + String((unsigned long)(readClock ? readClock() : 0)) + "}");
}

void WebServerManagerImpl::handleClockChange() {
  time_t wallTime = strtoul(server.arg("ts").c_str(), nullptr, 10);
  if (server.hasArg("auto") && !(wantsPhoneTime && wantsPhoneTime(wallTime))) return sendClock();
  if (!writeClock || wallTime >= 4102444800UL || !writeClock(wallTime)) {  // 2100-01-01
    server.send(400, "application/json", "{\"error\":\"clock not set\"}");
    return;
  }
  sendClock();
}

// True when the request was for another address, such as a phone's internet test
bool WebServerManagerImpl::sendToWelcomePage() {
  String box = WiFi.softAPIP().toString();
  String host = server.hostHeader();
  if (host.length() == 0 || host == box || host == box + ":80") return false;
  server.sendHeader("Location", "http://" + box + "/welcome");
  server.send(302, "text/plain", "");
  return true;
}

void WebServerManagerImpl::handleRoot() {
  if (sendToWelcomePage()) return;
  if (pageListener) pageListener();
  serveLogsFile("index.html");
}

void WebServerManagerImpl::handleFile() {
  if (sendToWelcomePage()) return;
  // Requests come in as "/index.html", "/highcharts.js", "/2026-07-05.json", etc.
  // (index.html references these as relative paths, e.g. "./highcharts.js").
  String uri = server.uri();
  if (uri.startsWith("/")) uri.remove(0, 1);
  if (uri.length() == 0) {
    handleRoot();
    return;
  }
  serveLogsFile(uri.c_str());
}

void WebServerManagerImpl::handleLogList() {
  File dir = SD.open(PATH_LOGS_ROOT);
  if (!dir) {
    server.send(500, "application/json", "[]");
    return;
  }

  String json = "[";
  bool first = true;
  File entry = dir.openNextFile();
  while (entry) {
    String name = entry.name();
    int slash = name.lastIndexOf('/');
    if (slash >= 0) name = name.substring(slash + 1);

    if (!entry.isDirectory() && name.endsWith(".json") && name != "keymap.json") {
      if (!first) json += ",";
      json += "\"" + name + "\"";
      first = false;
    }
    entry.close();
    entry = dir.openNextFile();
  }
  dir.close();
  json += "]";

  server.send(200, "application/json", json);
}
