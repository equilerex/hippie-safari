#include <Arduino.h>
#include <cstring>
#include <cstdio>
#include "InteractionCoordinator.h"

static const char* baseName(const char* path) {
  const char* slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

static EggMoment momentOfPoll(EasterEggPattern pattern) {
  bool hold = pattern == EasterEggPattern::LONG_HOLD_SUSTAINED || pattern == EasterEggPattern::MULTI_HOLD ||
              pattern == EasterEggPattern::ALL_BUTTONS_HELD;
  return hold ? EggMoment::HOLD : EggMoment::SETTLE;
}

void InteractionCoordinator::begin(uint8_t buttonCount, const uint8_t (&ports)[NUM_PCF8574_CHIPS]) {
  edges.begin(buttonCount, ports, millis());
  eggsReady = modules.eggs->initialize(buttonCount);
  if (!eggsReady) {
    Serial.println("[SYSTEM] Easter egg detector not ready");
  }
}

void InteractionCoordinator::onPorts(const uint8_t (&ports)[NUM_PCF8574_CHIPS]) {
  uint32_t now = millis();

  // A run that ended since the last tick settles before new edges join
  if (eggsReady) {
    EasterEggPattern pattern = modules.eggs->poll(now);
    if (pattern != EasterEggPattern::NONE) playEgg(pattern, momentOfPoll(pattern), now);
  }

  ButtonEdge changed[ButtonEdgeProcessor::MAX_EDGES];
  size_t count = edges.update(ports, now, changed);
  for (size_t i = 0; i < count; i++) {
    handleEdge(changed[i]);
  }
}

void InteractionCoordinator::handleEdge(const ButtonEdge& edge) {
  // An egg earlier in this same batch starts the lockout for the rest of it
  bool locked = edge.locked || edges.isLocked(edge.timeMs);
  bool secret = edge.button == PIN_EASTER_EGG;

  if (!edge.pressed) {
    // Flag presses made during a lockout, not the ones that started the egg
    modules.logger->logButtonReleased(edge.button, edge.holdMs, edge.pressedLocked);
    flushPolicy.onInteraction(edge.timeMs);
    if (!edge.pressedLocked && !secret) pressesSinceHeartbeat++;
  }
  if (locked) return;

  if (edge.pressed) {
    lastPresses[0] = lastPresses[1];
    lastPresses[1] = edge.button;
    if (eggsReady) {
      EasterEggPattern pattern = modules.eggs->recordPress(edge.button, edge.timeMs);
      if (pattern != EasterEggPattern::NONE) playEgg(pattern, EggMoment::PRESS, edge.timeMs);
    }
    return;
  }
  if (secret) return;

  // The release that completes an egg plays the egg instead of the clip
  if (eggsReady) {
    EasterEggPattern pattern = modules.eggs->recordRelease(edge.button, edge.timeMs);
    if (pattern != EasterEggPattern::NONE && playEgg(pattern, EggMoment::RELEASE, edge.timeMs)) return;
  }

  // Longer holds are gestures, not clicks
  if (edge.holdMs <= g_tuning.buttonClickMaxHoldMs) {
    playClick(edge.button);
  }
}

bool InteractionCoordinator::playEgg(EasterEggPattern pattern, EggMoment at, uint32_t atMs) {
  modules.eggs->clearGesture();

  Serial.print("[SYSTEM] Easter egg: ");
  Serial.println(getEasterEggPatternName(pattern));

  // An egg without a clip changes nothing
  // Current time selects the mode, as for a click
  const char* path = modules.playback->pickEasterEgg(pattern, modules.rtc->now());
  if (!path) return false;

  // One port read shares one timestamp. isLocked() is an unsigned subtract, so
  // a millis() taken after the file open looks like the lock has not started
  // and the next short release in this read plays a click over the egg.
  // The single secret button does not lock out other buttons so quick clicks
  // through tracks are not blocked.
  bool lock = pattern != EasterEggPattern::SECRET_BUTTON;
  if (lock) edges.lockout(atMs);

  // playFile() cuts the current clip either way. Only a started egg is a skip.
  bool started = modules.audio->playFile(path);
  modules.playback->endCurrent(started ? EndReason::EGG : EndReason::ERROR);
  if (!started) {
    if (lock) edges.cancelLockout();
    modules.display->showStandby();
    return false;
  }

  flushPolicy.onPlaybackStarted(millis());
  noticeShowing = false;
  uint8_t last = modules.content->getTypeCount() - 1;
  bool firstAndLast = (lastPresses[0] == 0 && lastPresses[1] == last) || (lastPresses[0] == last && lastPresses[1] == 0);
  if (pattern == EasterEggPattern::FAST_CLICK_PAIR && firstAndLast) modules.display->showShrug(baseName(path));
  else modules.display->showNowPlaying(baseName(path), 0, 0, true);
  modules.playback->notifyEasterEggStarted(pattern, at);
  return true;
}

void InteractionCoordinator::playClick(uint8_t button) {
  if (button >= modules.content->getTypeCount()) return;

  if (systemState == SystemState::STANDBY) {
    if (!modules.content->retrySDMount()) {
      modules.display->showDebug("SD Card Error", "Recovery...");
      return;
    }
    systemState = SystemState::READY;
    modules.playback->exitStandby();
    modules.display->showStandby();
  }

  // Current time selects the mode (0 without an RTC: the default mode)
  PlaybackRequest request = modules.playback->handleButtonEvent(button, modules.rtc->now());

  if (request.action == PlaybackAction::STOP_CLIP) {
    modules.audio->stop();
    modules.display->showStandby();
    return;
  }

  const char* path = modules.content->getVariantPath(request.typeIndex, request.variantIndex);
  if (path && modules.audio->playFile(path)) {
    flushPolicy.onPlaybackStarted(millis());
    noticeShowing = false;
    modules.display->showNowPlaying(baseName(path));
    modules.playback->notifyClipStarted(modules.audio->getDurationMs());
  } else {
    modules.playback->notifyClipFailed();
    modules.display->showStandby();
  }
}

void InteractionCoordinator::tick() {
  edges.expireLockout(millis());

  if (eggsReady) {
    EasterEggPattern pattern = modules.eggs->poll(millis());
    if (pattern != EasterEggPattern::NONE) playEgg(pattern, momentOfPoll(pattern), millis());
  }

  // Playing state as of the end of the previous tick (see LogFlushPolicy::onTick)
  bool wasPlaying = flushPolicy.wasPlayingLastTick();
  bool isPlaying = modules.audio->isPlaying();
  if (isPlaying) {
    if (!modules.audio->process()) {
      modules.playback->notifyClipFinished();
      Serial.println("[AUDIO] Playback finished");
      isPlaying = false;
      onAudioIdle();
    }
  } else if (wasPlaying) {
    Serial.println("[AUDIO] Stopped");
    modules.playback->endCurrent(EndReason::ERROR);  // No-op if already logged
    onAudioIdle();
  }
  flushPolicy.onTick(isPlaying, millis());

  if (noticeShowing && millis() - noticeStartMs >= HEALTH_NOTICE_MS) {
    noticeShowing = false;
    if (!isPlaying) modules.display->showStandby();
  }

  if (cardBusy) return;

  if (systemState == SystemState::STANDBY || systemState == SystemState::RECOVERING) {
    recoverFromStandby();
  }

  maintainLog(isPlaying);
}

void InteractionCoordinator::onAudioIdle() {
  if (modules.logger->isDegraded(millis())) {
    showHealthNotice();
  } else {
    modules.display->showStandby();
  }
}

// Brief and only when nothing is playing: never a permanent takeover
void InteractionCoordinator::showHealthNotice() {
  noticeShowing = true;
  noticeStartMs = millis();
  modules.display->showDebug("Telemetry", "disabled");
}

void InteractionCoordinator::onWebAccess() {
  if (!modules.audio->isPlaying() && modules.logger->isDegraded(millis())) {
    showHealthNotice();
  }
}

void InteractionCoordinator::maintainLog(bool isPlaying) {
  uint32_t now = millis();

  if (now - lastHeartbeatMs >= HEARTBEAT_INTERVAL_MS) {
    lastHeartbeatMs = now;
    modules.logger->logHeartbeat(now / 1000, pressesSinceHeartbeat, readVitals ? readVitals() : BoxVitals());
    pressesSinceHeartbeat = 0;
  }

  if (!isPlaying) modules.logger->retryAfterFailure(now);

  // Flush timing rules live in LogFlushPolicy (include/LogFlushPolicy.h)
  if (flushPolicy.shouldFlush(now, isPlaying, modules.logger->queueNeedsFlushing(),
                              modules.logger->getQueueSize())) {
    flushPolicy.onFlushResult(modules.logger->flushQueue(), now);
  }

  bool degraded = modules.logger->isDegraded(now);
  if (degraded != wasDegraded) {
    wasDegraded = degraded;
    Serial.println(degraded ? "[HEALTH] Logging DEGRADED" : "[HEALTH] Logging ok");
  }
}

void InteractionCoordinator::recoverFromStandby() {
  uint32_t now = millis();
  if (now - lastRetryMs <= SD_RETRY_INTERVAL_MS) return;
  lastRetryMs = now;

  if (modules.content->retrySDMount() && recover()) {
    systemState = SystemState::READY;
    modules.playback->exitStandby();
    modules.logger->logSDRecovered();
    Serial.println("System recovered from standby");
    modules.display->showStandby();  // In place of the problem
  }
}

void InteractionCoordinator::healthJson(char* out, size_t maxLen) const {
  uint32_t now = millis();
  snprintf(out, maxLen,
           "{\"logger\":\"%s\",\"queue\":%u,\"fails\":%lu,\"lastFlushAgoS\":%lu,\"uptimeS\":%lu}",
           modules.logger->isDegraded(now) ? "degraded" : "ok", (unsigned)modules.logger->getQueueSize(),
           (unsigned long)modules.logger->getFailedWriteCount(),
           (unsigned long)((now - modules.logger->getLastSuccessfulFlushMs()) / 1000),
           (unsigned long)(now / 1000));
}
