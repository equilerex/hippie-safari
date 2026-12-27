#include <cstring>
#include <SPI.h>
#include "SdLogSink.h"
#include "../include/Config.h"

bool SdLogSink::exists(const char* path) {
  return SD.exists(path);
}

bool SdLogSink::makeDir(const char* path) {
  return SD.mkdir(path);
}

bool SdLogSink::writeFile(const char* path, const char* content) {
  File file = SD.open(path, FILE_WRITE);
  if (!file) return false;
  size_t written = file.print(content);
  file.close();
  return written == strlen(content);
}

bool SdLogSink::readFile(const char* path, char* out, size_t maxLen) {
  File file = SD.open(path);
  if (!file) return false;
  int length = file.read((uint8_t*)out, maxLen - 1);
  file.close();
  if (length < 0) return false;
  out[length] = '\0';
  return true;
}

bool SdLogSink::openAppend(const char* path) {
  appendFile = SD.open(path, FILE_APPEND);
  return (bool)appendFile;
}

bool SdLogSink::append(const char* line) {
  return appendFile.print(line) == strlen(line);
}

void SdLogSink::close() {
  if (appendFile) appendFile.close();
}

bool SdLogSink::remount() {
  SD.end();
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  return SD.begin(PIN_SD_CS, SPI, SD_FREQUENCY_HZ);
}
