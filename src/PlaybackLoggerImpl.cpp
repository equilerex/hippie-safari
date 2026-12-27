#include <Arduino.h>
#include <ctime>
#include <cstring>
#include <cstdio>
#include <string>
#include "PlaybackLoggerImpl.h"
#include "../include/Config.h"

// Anything earlier means the clock was never set (no RTC, or boot failed before
// the sync). Those events go to unsynced.json instead of a fake 1970 day file.
static constexpr time_t EARLIEST_VALID_TIME = 1577836800;  // 2020-01-01

PlaybackLoggerImpl::Line::Line(time_t ts, uint32_t upMs, EventType type) : ts(ts) {
  buffer[0] = '\0';
  char head[64];
  snprintf(head, sizeof(head), "{\"ts\":%lu,\"up\":%lu,\"evt\":%u", (unsigned long)ts, (unsigned long)upMs,
           (unsigned)type);
  raw(head);
}

void PlaybackLoggerImpl::Line::raw(const char* piece) {
  size_t pieceLength = strlen(piece);
  // Keep room for the closing "}\n"
  if (length + pieceLength + 3 > sizeof(buffer)) return;
  memcpy(buffer + length, piece, pieceLength + 1);
  length += pieceLength;
}

void PlaybackLoggerImpl::Line::number(const char* key, long long value) {
  char field[48];
  snprintf(field, sizeof(field), ",\"%s\":%lld", key, value);
  raw(field);
}

void PlaybackLoggerImpl::Line::text(const char* key, const char* value, size_t maxChars) {
  if (!value || !value[0]) return;
  char field[160];
  size_t used = snprintf(field, sizeof(field), ",\"%s\":\"", key);
  for (size_t i = 0; value[i] && i < maxChars && used + 3 < sizeof(field); i++) {
    char c = value[i];
    if (c == '"' || c == '\\') {
      field[used++] = '\\';
    } else if ((unsigned char)c < 0x20) {
      c = ' ';
    }
    field[used++] = c;
  }
  field[used++] = '"';
  field[used] = '\0';
  raw(field);
}

void PlaybackLoggerImpl::Line::flag(const char* key) {
  char field[32];
  snprintf(field, sizeof(field), ",\"%s\":true", key);
  raw(field);
}

const char* PlaybackLoggerImpl::Line::finish() {
  memcpy(buffer + length, "}\n", 3);
  return buffer;
}

bool PlaybackLoggerImpl::initialize() {
  // Kill switch: presence of this marker file disables all logging, so the
  // log system can never be the thing that breaks base playback in the field.
  char disableMarkerPath[64];
  snprintf(disableMarkerPath, sizeof(disableMarkerPath), "%s/disable-logs.txt", PATH_LOGS_ROOT);
  // Re-runs on SD recovery, which also lifts a flush-failure suspension.
  loggingDisabled = sink.exists(disableMarkerPath);
  suspended = false;
  lastWriteFailed = false;
  consecutiveFlushFailures = 0;
  lastSuccessfulFlushMs = millis();
  if (loggingDisabled) {
    Serial.println("[LOG] disable-logs.txt present: logging disabled");
    return true;
  }

  if (!sink.exists(PATH_LOGS_ROOT) && !sink.makeDir(PATH_LOGS_ROOT)) {
    snprintf(lastError, sizeof(lastError), "Failed to create %s directory", PATH_LOGS_ROOT);
    lastWriteFailed = true;
    return false;
  }

  if (!runSelfTest()) {
    snprintf(lastError, sizeof(lastError), "Log self-test failed: cannot write and read back");
    Serial.println("[LOG] Self-test failed: DEGRADED");
    lastWriteFailed = true;
    failedWriteCount++;
  }

  writeKeymap();
  return true;
}

bool PlaybackLoggerImpl::runSelfTest() {
  char path[64];
  snprintf(path, sizeof(path), "%s/.selftest", PATH_LOGS_ROOT);
  char readBack[8] = {0};
  return sink.writeFile(path, "ok") && sink.readFile(path, readBack, sizeof(readBack)) &&
         strcmp(readBack, "ok") == 0;
}

PlaybackLoggerImpl::Line PlaybackLoggerImpl::startLine(EventType type) const {
  return Line(now(), millis(), type);
}

void PlaybackLoggerImpl::enqueue(Line& line) {
  if (loggingDisabled) {
    return;
  }
  if (eventQueue.size() >= MAX_LOG_QUEUE_SIZE) {
    eventQueue.pop();  // Drop the oldest
    if (droppedCount++ == 0) Serial.println("[LOG] Queue full: dropping the oldest events");
  }
  QueuedEvent queued;
  queued.ts = line.timestamp();
  queued.queuedMs = millis();
  strncpy(queued.json, line.finish(), sizeof(queued.json) - 1);
  queued.json[sizeof(queued.json) - 1] = '\0';
  eventQueue.push(queued);

  if (debugLoggingEnabled) {
    Serial.print("LOG: ");
    Serial.print(queued.json);
  }
}

void PlaybackLoggerImpl::logBare(EventType type) {
  Line line = startLine(type);
  enqueue(line);
}

void PlaybackLoggerImpl::logButtonReleased(uint8_t button, uint32_t holdMs, bool duringLockout, bool openedSettings) {
  Line line = startLine(EventType::BUTTON_RELEASED);
  line.number("btn", button);
  line.number("hold", holdMs);
  if (duringLockout) line.flag("lock");
  if (openedSettings) line.flag("set");
  enqueue(line);
}

void PlaybackLoggerImpl::logPlaybackStarted(uint8_t button, const char* typeName, const char* variantName,
                                            const char* modeName, uint32_t lengthMs) {
  Line line = startLine(EventType::PLAYBACK_STARTED);
  line.number("btn", button);
  line.text("type", typeName, 48);
  line.text("var", variantName, 96);
  line.text("mode", modeName, 32);
  line.number("len", lengthMs);
  if (clipSpeed != DEFAULT_SPEED_PERCENT) line.number("speed", clipSpeed);
  enqueue(line);
}

void PlaybackLoggerImpl::logPlaybackEnded(uint32_t playedMs, EndReason end) {
  Line line = startLine(EventType::PLAYBACK_ENDED);
  line.number("played", playedMs);
  line.text("end", getEndReasonName(end), 8);
  enqueue(line);
}

void PlaybackLoggerImpl::logPlaybackFailed(uint8_t button, const char* variantName) {
  Line line = startLine(EventType::PLAYBACK_ENDED);
  line.number("btn", button);
  line.text("var", variantName, 96);
  line.number("played", 0);
  line.text("end", getEndReasonName(EndReason::ERROR), 8);
  enqueue(line);
}

void PlaybackLoggerImpl::logEasterEggTriggered(EasterEggPattern pattern, const char* variantName, EggMoment at, bool shrug) {
  Line line = startLine(EventType::EASTER_EGG_TRIGGERED);
  line.number("egg", (uint8_t)pattern);
  line.text("var", variantName, 96);
  line.text("at", getEggMomentName(at), 8);
  if (shrug) line.flag("shrug");
  enqueue(line);
}

void PlaybackLoggerImpl::logEasterEggEnded(EasterEggPattern pattern, uint32_t playedMs, EndReason end) {
  Line line = startLine(EventType::EASTER_EGG_ENDED);
  line.number("egg", (uint8_t)pattern);
  line.number("played", playedMs);
  line.text("end", getEndReasonName(end), 8);
  enqueue(line);
}

void PlaybackLoggerImpl::logSpeedChanged(const SettingChange& change) {
  clipSpeed = change.to;
  logSettingChanged(EventType::SPEED_CHANGED, "speed", change);
}

void PlaybackLoggerImpl::logVolumeChanged(const SettingChange& change) {
  logSettingChanged(EventType::VOLUME_CHANGED, "volume", change);
}

void PlaybackLoggerImpl::logSettingChanged(EventType event, const char* name, const SettingChange& change) {
  Line line = startLine(event);
  line.number(name, change.to);
  line.number("from", change.from);
  line.number("steps", change.steps);
  line.text("by", change.by == ChangedBy::BUTTON ? "button" : "page", 8);
  enqueue(line);
}

void PlaybackLoggerImpl::logModeChanged(const char* typeName, const char* modeName) {
  Line line = startLine(EventType::MODE_CHANGED);
  line.text("type", typeName, 48);
  line.text("mode", modeName, 32);
  enqueue(line);
}

void PlaybackLoggerImpl::logFallbackUsed(const char* typeName, const char* attemptedModeName) {
  Line line = startLine(EventType::FALLBACK_USED);
  line.text("type", typeName, 48);
  line.text("mode", attemptedModeName, 32);
  enqueue(line);
}

void PlaybackLoggerImpl::logSDError(const char* message) {
  Line line = startLine(EventType::SD_ERROR);
  line.text("msg", message, 96);
  enqueue(line);
}

void PlaybackLoggerImpl::logSDRecovered() {
  logBare(EventType::SD_RECOVERED);
}

void PlaybackLoggerImpl::logConfigError(const char* typeName, const char* message) {
  Line line = startLine(EventType::CONFIG_ERROR);
  line.text("type", typeName, 48);
  line.text("msg", message, 96);
  enqueue(line);
}

void PlaybackLoggerImpl::logStandbyEntered() {
  logBare(EventType::STANDBY_ENTERED);
}

void PlaybackLoggerImpl::logStandbyExited() {
  logBare(EventType::STANDBY_EXITED);
}

void PlaybackLoggerImpl::logBoot(const char* resetReason, const BoxSettings& settings) {
  Line line = startLine(EventType::BOOT);
  line.text("reason", resetReason, 16);
  line.number("volume", settings.volumePercent);
  line.number("speed", settings.speedPercent);
  enqueue(line);
}

void PlaybackLoggerImpl::logHeartbeat(uint32_t uptimeS, uint32_t presses, const BoxVitals& vitals) {
  Line line = startLine(EventType::HEARTBEAT);
  line.number("uptime", uptimeS);
  line.number("q", eventQueue.size());
  line.number("fails", failedWriteCount);
  line.number("dropped", droppedCount);
  line.number("presses", presses);
  if (vitals.known) {
    line.number("heap", vitals.freeHeap);
    line.number("block", vitals.largestBlock);
    line.number("gap", vitals.audioGapMs);
    line.number("drift", vitals.clockDriftS);
  }
  enqueue(line);
}

void PlaybackLoggerImpl::logPathFor(time_t ts, char* outPath, size_t maxLen) {
  if (ts < EARLIEST_VALID_TIME) {
    snprintf(outPath, maxLen, "%s/unsynced.json", PATH_LOGS_ROOT);
    return;
  }
  struct tm* timeinfo = localtime(&ts);
  snprintf(outPath, maxLen, "%s/%04d-%02d-%02d.json", PATH_LOGS_ROOT,
           timeinfo->tm_year + 1900, timeinfo->tm_mon + 1, timeinfo->tm_mday);
}

void PlaybackLoggerImpl::recordFlushFailure() {
  // Caller spaces retries (LogFlushPolicy::FAILURE_RETRY_MS), so this limit
  // means "SD writes failing for a sustained stretch", not one hiccup.
  Serial.print("[LOG] Flush failed: ");
  Serial.println(lastError);
  failedWriteCount++;
  lastWriteFailed = true;
  if (!writeErrorLogged) {
    writeErrorLogged = true;
    logSDError(lastError);  // Stays queued until a write works
  }
  if (consecutiveFlushFailures < MAX_CONSECUTIVE_FLUSH_FAILURES) consecutiveFlushFailures++;
  if (consecutiveFlushFailures >= MAX_CONSECUTIVE_FLUSH_FAILURES && !suspended) {
    suspended = true;
    suspendedSinceMs = millis();
    Serial.println("[LOG] WARNING: logging suspended after repeated SD write failures");
  }
}

void PlaybackLoggerImpl::recordFlushSuccess() {
  consecutiveFlushFailures = 0;
  lastWriteFailed = false;
  lastSuccessfulFlushMs = millis();
  if (writeErrorLogged) {
    writeErrorLogged = false;
    logSDRecovered();
  }
}

void PlaybackLoggerImpl::retryAfterFailure(uint32_t nowMs) {
  if (!suspended || (nowMs - suspendedSinceMs) < LOG_REENABLE_MS) return;

  Serial.println("[LOG] Retrying the SD card");
  suspendedSinceMs = nowMs;
  if (!sink.remount()) return;
  if (!sink.exists(PATH_LOGS_ROOT)) sink.makeDir(PATH_LOGS_ROOT);
  suspended = false;
  consecutiveFlushFailures = MAX_CONSECUTIVE_FLUSH_FAILURES - 1;  // One attempt
}

bool PlaybackLoggerImpl::flushQueue() {
  if (loggingDisabled || suspended || eventQueue.empty()) {
    return true;  // Don't touch SD at all
  }

  // One open per day file. Events are filed by their own timestamp, so a batch
  // that spans midnight is split.
  char openPath[64] = {0};
  char path[64];
  bool success = true;
  while (success && !eventQueue.empty()) {
    const QueuedEvent& queued = eventQueue.front();
    logPathFor(queued.ts, path, sizeof(path));
    if (strcmp(path, openPath) != 0) {
      if (openPath[0]) sink.close();
      openPath[0] = '\0';
      if (!sink.openAppend(path)) {
        snprintf(lastError, sizeof(lastError), "Cannot open log file: %s", path);
        success = false;
        break;
      }
      strcpy(openPath, path);
    }
    if (!sink.append(queued.json)) {
      snprintf(lastError, sizeof(lastError), "Failed to write to log file: %s", path);
      success = false;
      break;  // Keep the event queued for the retry
    }
    eventQueue.pop();
  }
  if (openPath[0]) sink.close();

  if (success) {
    recordFlushSuccess();
  } else {
    recordFlushFailure();
  }
  return success;
}

bool PlaybackLoggerImpl::queueNeedsFlushing() const {
  return !eventQueue.empty();
}

size_t PlaybackLoggerImpl::getQueueSize() const {
  return eventQueue.size();
}

bool PlaybackLoggerImpl::isDegraded(uint32_t nowMs) const {
  if (suspended || lastWriteFailed) return true;
  if (loggingDisabled || eventQueue.empty()) return false;
  // Age of the oldest unwritten event. Signed: it may be newer than nowMs.
  return (int32_t)(nowMs - eventQueue.front().queuedMs) >= (int32_t)LOG_STALE_MS;
}

uint32_t PlaybackLoggerImpl::getFailedWriteCount() const {
  return failedWriteCount;
}

uint32_t PlaybackLoggerImpl::getLastSuccessfulFlushMs() const {
  return lastSuccessfulFlushMs;
}

void PlaybackLoggerImpl::setDebugLogging(bool enabled) {
  debugLoggingEnabled = enabled;
}

const char* PlaybackLoggerImpl::getLastError() const {
  return lastError;
}

void PlaybackLoggerImpl::writeKeymap() {
  std::string keymap =
      "{\n"
      "  \"eventTypes\": {\n"
      "    \"2\": \"PLAYBACK_STARTED\",\n"
      "    \"3\": \"PLAYBACK_ENDED\",\n"
      "    \"4\": \"MODE_CHANGED\",\n"
      "    \"5\": \"SD_ERROR\",\n"
      "    \"6\": \"SD_RECOVERED\",\n"
      "    \"7\": \"CONFIG_ERROR\",\n"
      "    \"8\": \"STANDBY_ENTERED\",\n"
      "    \"9\": \"STANDBY_EXITED\",\n"
      "    \"11\": \"EASTER_EGG_TRIGGERED\",\n"
      "    \"12\": \"EASTER_EGG_ENDED\",\n"
      "    \"13\": \"BUTTON_RELEASED\",\n"
      "    \"14\": \"FALLBACK_USED\",\n"
      "    \"15\": \"BOOT\",\n"
      "    \"16\": \"HEARTBEAT\",\n"
      "    \"19\": \"SPEED_CHANGED\",\n"
      "    \"20\": \"VOLUME_CHANGED\"\n"
      "  },\n"
      "  \"easterEggPatterns\": {\n";
  for (uint8_t i = 1; i < EASTER_EGG_PATTERN_COUNT; i++) {
    char entry[64];
    snprintf(entry, sizeof(entry), "    \"%u\": \"%s\"%s\n", i, getEasterEggPatternName((EasterEggPattern)i),
             i + 1 < EASTER_EGG_PATTERN_COUNT ? "," : "");
    keymap += entry;
  }
  keymap +=
      "  },\n"
      "  \"schema\": \"ts=unix_epoch_s, up=ms_since_boot, evt=eventType, btn=button, type=folder, clip=index, "
      "var=folder/file (eggs: file), len=clip_ms at its speed, speed=percent (missing: 100), played=ms, end=done|click|egg|error, egg=patternId, "
      "at=press|release|settle|hold, shrug=first_and_last_button, hold=ms, lock=press_during_egg_lockout, set=held_to_change_settings, volume=percent, "
      "from=percent_before, steps=presses_or_slider_moves, by=button|page\"\n"
      "}\n";

  char path[64];
  snprintf(path, sizeof(path), "%s/keymap.json", PATH_LOGS_ROOT);
  if (!sink.writeFile(path, keymap.c_str())) {
    snprintf(lastError, sizeof(lastError), "Cannot write keymap");
  }
}
