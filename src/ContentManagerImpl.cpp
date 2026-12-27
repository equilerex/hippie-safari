#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include "ContentManagerImpl.h"
#include "../include/Config.h"

bool ContentManagerImpl::initialize() {
  // Initialize SPI for SD card
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);

  // After a restart in the middle of a read the card still waits to send the rest and refuses at first
  bool mounted = false;
  for (uint8_t attempt = 0; attempt < 4 && !mounted; attempt++) {
    if (attempt) {
      SD.end();
      delay(250);
    }
    mounted = SD.begin(PIN_SD_CS, SPI, SD_FREQUENCY_HZ);
  }
  if (!mounted) {
    snprintf(lastError, sizeof(lastError), "SD.begin() failed");
    state.sdAvailable = false;
    state.contentDiscovered = false;
    return false;
  }

  state.sdAvailable = true;
  state.lastScanTimeMs = millis();

  return discoverContent();
}

bool ContentManagerImpl::discoverContent() {
  if (!state.sdAvailable) {
    snprintf(lastError, sizeof(lastError), "SD not available");
    return false;
  }

  state.lastScanTimeMs = millis();
  cardCheck.reset();
  bool saved = loadSavedList();
  if (!saved) scanCard();
  Serial.print(saved ? "[BOOT] Saved clip list ms: " : "[BOOT] Card scan ms: ");
  Serial.println(millis() - state.lastScanTimeMs);

  state.typesFound = content.types.size();
  state.contentDiscovered = state.typesFound > 0;
  if (!state.contentDiscovered) snprintf(lastError, sizeof(lastError), "No type folders found or no variants discovered");
  return state.contentDiscovered;
}

#ifdef HIPPIE_WEB_BUILD
// The browser reads its list from memory, there is nothing to save
bool ContentManagerImpl::loadSavedList() { return false; }

void ContentManagerImpl::scanCard() {
  content = ClipList();
  CardScanner scanner;
  while (scanner.step([this](const std::string& line) { content.add(line); })) {}
  content.finish();
}

bool ContentManagerImpl::cardChanged() { return false; }
void ContentManagerImpl::forgetSavedList() {}
#else
// First line, then the lines of ClipList, then "END" with their hash. A file that a power cut
// left unfinished has no matching end and is not used. Another format needs another number.
static const char* SAVED_LIST_PATH = "/clip-list.txt";
static const char* SAVED_LIST_START = "hippie-safari-clips 1";
static const char* SAVED_LIST_END = "END ";

bool ContentManagerImpl::loadSavedList() {
  if (!SD.exists(SAVED_LIST_PATH)) return false;
  File file = SD.open(SAVED_LIST_PATH);
  if (!file) return false;

  content = ClipList();
  LineHash hash;
  bool started = false, complete = false, valid = true;
  std::string line;
  static uint8_t piece[1024];
  auto take = [&]() {
    if (!started) valid = started = line == SAVED_LIST_START;
    else if (line.rfind(SAVED_LIST_END, 0) == 0) {
      complete = true;
      valid = line.substr(strlen(SAVED_LIST_END)) == std::to_string(hash.value());
    } else {
      hash.add(line);
      content.add(line);
    }
    line.clear();
  };
  size_t length;
  while (valid && !complete && (length = file.read(piece, sizeof(piece))) > 0) {
    for (size_t i = 0; i < length && valid && !complete; i++) {
      if (piece[i] == '\n') take();
      else line += (char)piece[i];
    }
  }
  file.close();
  content.finish();
  if (!valid || !complete || content.types.empty()) {
    Serial.println("[BOOT] Saved clip list not usable");
    return false;
  }

  cardCheck.reset(new CardCheck());
  cardCheck->savedHash = hash.value();
  return true;
}

void ContentManagerImpl::scanCard() {
  content = ClipList();
  LineHash hash;
  File file = SD.open(SAVED_LIST_PATH, FILE_WRITE);
  if (file) file.printf("%s\n", SAVED_LIST_START);

  CardScanner scanner;
  uint8_t shown = 0;
  while (scanner.step([&](const std::string& line) {
    content.add(line);
    hash.add(line);
    if (file) file.printf("%s\n", line.c_str());
  })) {
    if (scanner.percent() >= shown + 10) {
      shown = scanner.percent();
      if (onProgress) onProgress(shown);
    }
  }
  content.finish();

  if (file) {
    if (!content.types.empty()) file.printf("%s%s\n", SAVED_LIST_END, std::to_string(hash.value()).c_str());
    file.close();
  }
}

bool ContentManagerImpl::cardChanged() {
  if (!cardCheck) return false;
  CardCheck& check = *cardCheck;
  if (check.scanner.step([&](const std::string& line) { check.hash.add(line); })) return false;

  uint32_t found = check.hash.value();
  if (found == check.savedHash) {
    Serial.println("[CARD] Clips are the same as in the saved list");
    cardCheck.reset();
    return false;
  }
  // Twice the same answer, so one bad read does not count as a change
  if (!check.scannedBefore || found != check.lastHash) {
    check.scannedBefore = true;
    check.lastHash = found;
    check.hash = LineHash();
    check.scanner = CardScanner();
    return false;
  }
  cardCheck.reset();
  // With the old list still there, the box would restart again and again
  return SD.remove(SAVED_LIST_PATH);
}

void ContentManagerImpl::forgetSavedList() {
  cardCheck.reset();  // It holds a folder open
  if (SD.exists(SAVED_LIST_PATH)) SD.remove(SAVED_LIST_PATH);
}
#endif

uint8_t ContentManagerImpl::getTypeCount() const {
  return content.types.size();
}

const TypeContent* ContentManagerImpl::getType(uint8_t typeIndex) const {
  if (typeIndex < content.types.size()) {
    return &content.types[typeIndex];
  }
  return nullptr;
}

const std::vector<TypeContent>& ContentManagerImpl::getAllTypes() const {
  return content.types;
}

const char* ContentManagerImpl::getVariantPath(uint8_t typeIndex, uint8_t variantIndex) const {
  static char path[256];
  const TypeContent* type = getType(typeIndex);
  if (!type || variantIndex >= type->variants.size()) {
    return nullptr;
  }

  snprintf(path, sizeof(path), "%s/%s/%s", PATH_TYPES_ROOT, type->folderName.c_str(),
           type->variants[variantIndex].c_str());
  return path;
}

uint8_t ContentManagerImpl::getVariantCount(uint8_t typeIndex) const {
  const TypeContent* type = getType(typeIndex);
  return type ? type->variants.size() : 0;
}

bool ContentManagerImpl::typeHasContent(uint8_t typeIndex) const {
  const TypeContent* type = getType(typeIndex);
  return type && type->variants.size() > 0;
}

const ContentState& ContentManagerImpl::getContentState() const {
  return state;
}

bool ContentManagerImpl::retrySDMount() {
  if (state.sdAvailable) {
    return true;  // Already mounted
  }

  // Try to remount SD
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  if (!SD.begin(PIN_SD_CS, SPI, SD_FREQUENCY_HZ)) {
    snprintf(lastError, sizeof(lastError), "SD remount failed");
    return false;
  }

  state.sdAvailable = true;

  // Retry content discovery
  if (discoverContent()) {
    Serial.println("SD recovered, content rediscovered");
    return true;
  }

  return false;
}

const TypeContent* ContentManagerImpl::getEasterEgg(EasterEggPattern pattern) const {
  auto it = content.eggs.find(pattern);
  return it == content.eggs.end() ? nullptr : &it->second;
}

const char* ContentManagerImpl::getEasterEggVariantPath(EasterEggPattern pattern, uint8_t variantIndex) const {
  const TypeContent* egg = getEasterEgg(pattern);
  if (!egg || variantIndex >= egg->variants.size()) {
    return nullptr;
  }

  static char fullPath[256];
  snprintf(fullPath, sizeof(fullPath), "%s/%s/%s",
           PATH_EASTER_EGG, egg->folderName.c_str(), egg->variants[variantIndex].c_str());
  return fullPath;
}

const char* ContentManagerImpl::getLastError() const {
  return lastError;
}
