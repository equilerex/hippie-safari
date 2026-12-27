#include <Arduino.h>
#include <WiFi.h>
#include <cerrno>
#include <lwip/sockets.h>
#include "FileRoutes.h"
#include "CardPath.h"
#include "SplashList.h"
#include "ModeConfigParser.h"
#include "FilesPage.h"  // Generated from box-page/ by scripts/embed-files-page.py
#include "../include/Config.h"

constexpr size_t PIECE_BYTES = 65536;
constexpr size_t MAX_JSON_BYTES = 8192;  // The firmware reads no longer config or settings file
constexpr uint32_t SESSION_MS = 30 * 60 * 1000;
constexpr uint32_t WRONG_PASSWORD_WAIT_MS = 2000;
constexpr uint32_t PHONE_GONE_MS = 5000;
static const char* COOKIE = "hippie_files=";

bool sendToPhone(WiFiClient& client, const uint8_t* data, size_t length, const std::function<void()>& keepPlaying) {
  uint32_t lastTakenMs = millis();
  while (length > 0) {
    int taken = send(client.fd(), data, length, MSG_DONTWAIT);
    if (taken > 0) {
      data += taken;
      length -= taken;
      lastTakenMs = millis();
      continue;
    }
    if (taken < 0 && errno != EAGAIN && errno != EWOULDBLOCK) return false;
    if (millis() - lastTakenMs > PHONE_GONE_MS) return false;
    if (keepPlaying) keepPlaying();
    delay(1);
  }
  return true;
}

static std::string asJson(const std::string& text) {
  std::string json = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') json += '\\';
    json += (unsigned char)c < 0x20 ? ' ' : c;
  }
  return json + "\"";
}

static bool isFolder(const std::string& path) {
  File file = SD.open(path.c_str());
  return file && file.isDirectory();
}

static size_t sizeOf(const std::string& path) {
  if (!SD.exists(path.c_str())) return 0;
  File file = SD.open(path.c_str());
  return file && !file.isDirectory() ? file.size() : 0;
}

void FileRoutes::begin() {
  static const char* HEADERS[] = {"Cookie", "X-Offset", "Accept-Encoding"};
  server.collectHeaders(HEADERS, 3);
  if (strcmp(FILES_PASSWORD, "hippie-safari") == 0) {
    Serial.println("[WEB] The files page has the public default password. Set your own in local.ini");
  }

  server.on("/files", HTTP_GET, [this]() { sendPage(); });
  server.on("/files/login", HTTP_POST, [this]() { login(); });
  onCard("/files/state", HTTP_GET, &FileRoutes::sendState);
  onCard("/files/space", HTTP_GET, &FileRoutes::sendSpace);
  onCard("/files/list", HTTP_GET, &FileRoutes::sendList);
  onCard("/files/info", HTTP_GET, &FileRoutes::sendInfo);
  onCard("/files/get", HTTP_GET, &FileRoutes::sendPiece);
  onCard("/files/commit", HTTP_POST, &FileRoutes::commit);
  onCard("/files/move", HTTP_POST, &FileRoutes::move);
  onCard("/files/mkdir", HTTP_POST, &FileRoutes::makeFolder);
  onCard("/files/delete", HTTP_POST, &FileRoutes::moveToTrash);
  onCard("/files/purge", HTTP_POST, &FileRoutes::purge);
  onCard("/files/apply", HTTP_POST, &FileRoutes::requestRestart);
  onCard("/files/pause", HTTP_POST, &FileRoutes::requestPause);
  server.on("/files/piece", HTTP_PUT, [this]() { answerPiece(); }, [this]() { receivePiece(); });
}

void FileRoutes::onCard(const char* uri, HTTPMethod method, Handler handler) {
  server.on(uri, method, [this, handler]() {
    if (!isLoggedIn()) return fail(401, "Log in first");
    if (!box.cardReady()) return fail(503, "The box cannot read its card");
    box.setCardBusy(true);
    (this->*handler)();
    box.setCardBusy(false);
  });
}

// Every name leads to the box
bool FileRoutes::isOwnAddress() {
  String host = server.hostHeader();
  String address = WiFi.softAPIP().toString();
  return host == address || host == address + ":80";
}

bool FileRoutes::isLoggedIn() {
  if (!isOwnAddress()) return false;
  if (session.empty() || millis() - lastRequestMs > SESSION_MS) {
    session.clear();
    return false;
  }
  if (server.header("Cookie").indexOf((COOKIE + session).c_str()) < 0) return false;
  lastRequestMs = millis();
  return true;
}

void FileRoutes::fail(int status, const char* message) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json", ("{\"error\":" + asJson(message) + "}").c_str());
}

void FileRoutes::done() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", "{\"ok\":true}");
}

std::string FileRoutes::pathArgument(const char* name) {
  std::string path = server.arg(name).c_str();
  return CardPath::isSafe(path) ? path : "";
}

void FileRoutes::sendPage() {
  // The login only counts for the address of the box
  if (!isOwnAddress()) {
    server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/files");
    server.send(302, "text/plain", "");
    return;
  }
  server.sendHeader("Cache-Control", "no-cache");
  server.sendHeader("Content-Encoding", "gzip");
  server.setContentLength(sizeof(FILES_PAGE));
  server.send(200, "text/html", "");
  WiFiClient client = server.client();
  sendToPhone(client, FILES_PAGE, sizeof(FILES_PAGE), box.keepPlaying);
}

void FileRoutes::login() {
  if (wrongPassword && millis() - lastWrongPasswordMs < WRONG_PASSWORD_WAIT_MS) return fail(429, "Wait two seconds and try again");
  wrongPassword = server.arg("password") != FILES_PASSWORD;
  if (wrongPassword) {
    lastWrongPasswordMs = millis();
    return fail(401, "Wrong password");
  }
  char token[33];
  snprintf(token, sizeof(token), "%08x%08x%08x%08x", (unsigned)esp_random(), (unsigned)esp_random(),
           (unsigned)esp_random(), (unsigned)esp_random());
  session = token;
  used = true;
  lastRequestMs = millis();
  server.sendHeader("Set-Cookie", String(COOKIE) + token + "; Path=/files; HttpOnly; SameSite=Strict");
  done();
}

void FileRoutes::sendState() {
  char json[128];
  snprintf(json, sizeof(json), "{\"ts\":%lu,\"changed\":%s,\"uploadSize\":%u}", (unsigned long)box.readClock(),
           changed ? "true" : "false", (unsigned)sizeOf(CardPath::UPLOAD));
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void FileRoutes::sendSpace() {
  char json[64];
  snprintf(json, sizeof(json), "{\"total\":%llu,\"used\":%llu}", SD.totalBytes(), SD.usedBytes());
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

// Names only. A size would open every file, which took 71 s for 615 clips.
void FileRoutes::sendList() {
  std::string path = pathArgument("path");
  File folder = path.empty() || !SD.exists(path.c_str()) ? File() : SD.open(path.c_str());
  if (!folder || !folder.isDirectory()) return fail(404, "No such folder");

  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  std::string part = "[";
  bool first = true;
  while (true) {
    bool isDirectory = false;
    String entry = folder.getNextFileName(&isDirectory);
    if (entry.length() == 0) break;
    part += std::string(first ? "" : ",") + "{\"name\":" + asJson(CardPath::nameOf(entry.c_str())) +
            ",\"folder\":" + (isDirectory ? "true}" : "false}");
    first = false;
    if (part.size() > 700) {
      server.sendContent(part.c_str());
      part.clear();
      box.keepPlaying();
    }
  }
  folder.close();
  server.sendContent((part + "]").c_str());
  server.sendContent("");
}

void FileRoutes::sendInfo() {
  std::string path = pathArgument("path");
  if (path.empty() || !SD.exists(path.c_str())) return fail(404, "No such file");
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", ("{\"size\":" + std::to_string(sizeOf(path)) + "}").c_str());
}

void FileRoutes::sendPiece() {
  std::string path = pathArgument("path");
  size_t from = strtoul(server.arg("from").c_str(), nullptr, 10);
  // The newest events are still in memory
  if (from > 0) pieceMoves();  // Not for the small files the page itself reads
  if (from == 0 && CardPath::isInside(path, PATH_LOGS_ROOT)) box.flushLog();

  File file = path.empty() || !SD.exists(path.c_str()) ? File() : SD.open(path.c_str());
  if (!file || file.isDirectory()) return fail(404, "No such file");
  size_t size = file.size();
  if (from > size || !file.seek(from)) return fail(416, "The file is shorter now");

  size_t left = min(PIECE_BYTES, size - from);
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("Content-Disposition", "attachment");
  server.sendHeader("X-Size", String((unsigned)size));
  server.setContentLength(left);
  server.send(200, "application/octet-stream", "");
  WiFiClient client = server.client();
  static uint8_t part[1024];
  while (left > 0) {
    size_t length = file.read(part, min(sizeof(part), left));
    if (length == 0 || length > left || !sendToPhone(client, part, length, box.keepPlaying)) break;
    left -= length;
    box.keepPlaying();
  }
  file.close();
}

// Called for every part of the body, before the library knows about ?arguments
void FileRoutes::pieceMoves() {
  copied = true;
  lastPieceMs = millis();
}

// The upload is gone then. After a 500 the page sends the file again from its start.
void FileRoutes::loseUpload(int error) {
  if (upload) upload.close();
  SD.remove(CardPath::UPLOAD);
  Serial.printf("[WEB] Upload lost, error %d\n", error);
  uploadStatus = error == ENOSPC ? 507 : 500;
  uploadError = error == ENOSPC ? "The card is full. Empty the trash" : "The card did not take the file. Try again";
}

void FileRoutes::receivePiece() {
  HTTPRaw& raw = server.raw();
  if (raw.status == RAW_START || raw.status == RAW_WRITE) server.waitForBody(server.clientContentLength() - raw.totalSize);

  if (raw.status == RAW_START) {
    uploadStatus = 200;
    size_t offset = strtoul(server.header("X-Offset").c_str(), nullptr, 10);
    if (!isLoggedIn()) {
      uploadStatus = 401;
      uploadError = "Log in first";
    } else if (server.clientContentLength() > PIECE_BYTES) {
      uploadStatus = 413;
      uploadError = "Send at most 64 KB at a time";
    } else if (!box.cardReady()) {
      uploadStatus = 503;
      uploadError = "The box cannot read its card";
    } else if (offset != 0 && offset != sizeOf(CardPath::UPLOAD)) {
      uploadStatus = 409;
      uploadError = "Another part comes next";
    } else {
      if (offset == 0) box.stopClip();  // It would stutter, the card is slow
      upload = SD.open(CardPath::UPLOAD, offset == 0 ? FILE_WRITE : FILE_APPEND);
      if (upload) {
        box.setCardBusy(true);
        uploadEnd = offset + server.clientContentLength();
      } else {
        uploadStatus = 500;
        uploadError = "The card did not take the file. Try again";
      }
    }
    // The library reads a refused body to its end. Too much of it: cut the line.
    if (uploadStatus != 200 && server.clientContentLength() > PIECE_BYTES) shutdown(server.client().fd(), SHUT_RDWR);
    return;
  }

  if (raw.status == RAW_WRITE) {
    errno = 0;
    if (upload && upload.write(raw.buf, raw.currentSize) != raw.currentSize) loseUpload(errno);
    pieceMoves();
    box.keepPlaying();
    return;
  }

  // The end, or a lost connection. What arrived stays, the page goes on from there.
  errno = 0;
  if (upload) upload.flush();  // Writes are buffered, so a problem may only show here
  lastWriteError = errno;
  if (upload) upload.close();
  box.setCardBusy(false);
}

void FileRoutes::answerPiece() {
  if (uploadStatus != 200) return fail(uploadStatus, uploadError);
  size_t size = sizeOf(CardPath::UPLOAD);
  if (size != uploadEnd) {
    loseUpload(lastWriteError);
    return fail(uploadStatus, uploadError);
  }
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", ("{\"size\":" + std::to_string(size) + "}").c_str());
}

// Nothing when the file can go into place
const char* FileRoutes::problemInUpload(const std::string& path, size_t size) {
  if (CardPath::isSame(path, CardPath::SPLASHES_FILE)) return size > SplashList::MAX_FILE_BYTES ? "The list of texts can be 24 KB at most" : nullptr;
  bool isConfig = CardPath::isTimeConfig(path), isSettings = CardPath::isSame(path, CardPath::SETTINGS);
  if (!isConfig && !isSettings) return nullptr;
  if (size == 0 || size > MAX_JSON_BYTES) return "The box cannot read this file: empty or over 8 KB";

  std::string json(size, ' ');
  File file = SD.open(CardPath::UPLOAD);
  if (!file || file.read((uint8_t*)&json[0], size) != size) return "The box cannot read its card";
  file.close();
  if (isConfig) {
    ModeConfig config;
    return parseModeConfigJson(json.c_str(), "upload", config) ? nullptr : "The box cannot read these times";
  }
  RuntimeTuning tuning;
  return tuning.loadFromJson(json.c_str()) ? nullptr : "The box cannot read these settings";
}

void FileRoutes::commit() {
  std::string path = pathArgument("path");
  size_t size = strtoul(server.arg("size").c_str(), nullptr, 10);
  if (!CardPath::isGoodNewPath(path) || CardPath::isSame(path, CardPath::UPLOAD) || CardPath::isSame(path, CardPath::CHANGES) ||
      CardPath::isSame(path, CardPath::CLIP_LIST) || CardPath::isInside(path, CardPath::TRASH)) {
    return fail(400, "This name does not work on the card");
  }
  if (!SD.exists(CardPath::UPLOAD) || sizeOf(CardPath::UPLOAD) != size) return fail(409, "The upload is not complete");
  if (const char* problem = problemInUpload(path, size)) return fail(422, problem);

  bool isLog = CardPath::isInside(path, PATH_LOGS_ROOT);
  if (isLog && !box.flushLog()) return fail(503, "The box cannot write its log");
  bool exists = SD.exists(path.c_str());
  if (exists && isFolder(path)) return fail(409, "There is a folder with this name");
  if (server.hasArg("expected") && sizeOf(path) != strtoul(server.arg("expected").c_str(), nullptr, 10)) {
    return fail(409, "The file changed since you opened it");
  }
  if (exists && server.arg("replace") != "1") return fail(409, "There is a file with this name");

  if (!prepareChange(path)) return fail(500, "The card takes no changes");
  if (isLog) SD.remove((path + ".gz").c_str());  // Belongs to the old version. The page sends a new one
  if (exists && !trash(path)) return fail(500, "The old file could not be moved to the trash");
  if (!note(exists ? "replace" : "add", "", path) || !SD.rename(CardPath::UPLOAD, path.c_str())) {
    return fail(500, "The file could not be put in place");
  }
  done();
}

void FileRoutes::move() {
  std::string from = pathArgument("from"), to = pathArgument("to");
  if (!CardPath::canMove(from, to)) return fail(400, "This cannot be moved there");
  if (!SD.exists(from.c_str())) return fail(404, "It is not there any more");
  if (SD.exists(to.c_str()) && !CardPath::isSame(from, to)) return fail(409, "The name is taken");
  if (CardPath::isInside(from, PATH_LOGS_ROOT) && !box.flushLog()) return fail(503, "The box cannot write its log");
  if (!prepareChange(from) || !prepareChange(to)) return fail(500, "The card takes no changes");
  if (!note("move", from, to) || !SD.rename(from.c_str(), to.c_str())) return fail(500, "The card refused the move");
  done();
}

void FileRoutes::makeFolder() {
  std::string path = pathArgument("path");
  if (!CardPath::isGoodNewPath(path)) return fail(400, "This name does not work on the card");
  if (SD.exists(path.c_str())) return fail(409, "The name is taken");
  if (!prepareChange(path) || !note("folder", "", path) || !SD.mkdir(path.c_str())) return fail(500, "The card refused the folder");
  done();
}

void FileRoutes::moveToTrash() {
  std::string path = pathArgument("path");
  if (path.empty() || CardPath::isProtected(path) || CardPath::isInside(path, CardPath::TRASH)) return fail(400, "The box needs this");
  if (!SD.exists(path.c_str())) return fail(404, "It is not there any more");
  if (CardPath::isInside(path, PATH_LOGS_ROOT) && !box.flushLog()) return fail(503, "The box cannot write its log");
  if (!prepareChange(path) || !trash(path)) return fail(500, "The card refused the move to the trash");
  done();
}

// One file or one empty folder. The page walks the trash.
void FileRoutes::purge() {
  std::string path = pathArgument("path");
  if (!CardPath::isInside(path, CardPath::TRASH)) return fail(400, "Only the trash can be emptied");
  if (!SD.exists(path.c_str())) return done();
  if (!(isFolder(path) ? SD.rmdir(path.c_str()) : SD.remove(path.c_str()))) return fail(500, "The card kept it");
  done();
}

void FileRoutes::requestRestart() {
  restart = true;
  done();
}

void FileRoutes::requestPause() {
  pause = true;
  done();
}

// Before the card changes, so a power cut in between leads to a fresh scan
bool FileRoutes::prepareChange(const std::string& path) {
  // Nothing locks a file on the card. Removing one that plays would damage others.
  if (CardPath::isInside(path, PATH_AUDIO_ROOT)) box.stopClip();
  if (CardPath::isSame(path, CardPath::SPLASHES_FILE)) box.splashesChanged();
  if (!CardPath::needsRestart(path)) return true;
  if (!changed || SD.exists(CardPath::CLIP_LIST)) box.forgetClipList();
  changed = true;
  return !SD.exists(CardPath::CLIP_LIST);
}

bool FileRoutes::trash(const std::string& path) {
  if (!SD.exists(CardPath::TRASH) && !SD.mkdir(CardPath::TRASH)) return false;
  uint32_t number = box.readClock();
  std::string target;
  do {
    target = std::string(CardPath::TRASH) + "/" + std::to_string(number++) + "~" + CardPath::nameOf(path);
  } while (SD.exists(target.c_str()));
  return note("trash", path, target) && SD.rename(path.c_str(), target.c_str());
}

// time, action, old path, new path. The trash finds the old place of a file here.
bool FileRoutes::note(const char* action, const std::string& from, const std::string& to) {
  time_t now = box.readClock();
  char when[24];
  strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));
  File file = SD.open(CardPath::CHANGES, FILE_APPEND);
  if (!file) return false;
  std::string line = std::string(when) + "\t" + action + "\t" + from + "\t" + to + "\n";
  bool written = file.print(line.c_str()) == line.size();
  file.close();
  return written;
}
