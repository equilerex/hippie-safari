#include <Arduino.h>
#include <algorithm>
#include <cstring>
#include "PlaybackControllerImpl.h"

static const char* baseName(const char* path) {
  const char* slash = strrchr(path, '/');
  return slash ? slash + 1 : path;
}

bool PlaybackControllerImpl::initialize() {
  if (!contentMgr || !configLoader || !logger) {
    snprintf(lastError, sizeof(lastError), "Dependencies not set");
    return false;
  }

  uint8_t typeCount = contentMgr->getTypeCount();
  if (typeCount == 0) {
    snprintf(lastError, sizeof(lastError), "No types discovered");
    return false;
  }

  // Initialize variant index storage (all start at 0)
  variantIndices.resize(typeCount, 0);
  currentModeIndices.resize(typeCount, 0);
  openPrependModes.resize(typeCount, 0);

  currentState.currentTypeIndex = 0xFF;  // No type selected yet
  currentState.currentVariantIndex = 0;
  currentState.isPlaying = false;
  currentState.currentModeIndex = 0;
  currentEgg = EasterEggPattern::NONE;

  return true;
}

PlaybackRequest PlaybackControllerImpl::handleButtonEvent(uint8_t typeIndex, time_t eventTime) {
  endCurrent(EndReason::CLICK);

  PlaybackRequest request;
  request.action = PlaybackAction::STOP_CLIP;
  request.typeIndex = typeIndex;
  request.variantIndex = 0;
  request.requestTimeMs = millis();

  const TypeContent* typeContent = contentMgr->getType(typeIndex);
  if (typeIndex >= variantIndices.size() || !typeContent || !contentMgr->typeHasContent(typeIndex)) {
    snprintf(lastError, sizeof(lastError), "Type %u has no content", typeIndex);
    return request;
  }

  resetAllOnPrependChange(eventTime);

  ModeSelectionResult modeResult = configLoader->selectModeForTime(typeIndex, eventTime);
  const char* typeName = typeContent->folderName.c_str();
  const char* modeName = modeResult.modeFound ? modeResult.modeName.c_str() : "default";

  // Mode switched: the clip list is different, start it from the top
  if (modeResult.modeFound && currentModeIndices[typeIndex] != modeResult.modeIndex) {
    resetVariantIndex(typeIndex);
    currentModeIndices[typeIndex] = modeResult.modeIndex;
    logger->logModeChanged(typeName, modeName);
  }

  bool usedDefaultFallback = false;
  std::vector<std::string> activeVariants = getActiveVariants(typeIndex, modeName, modeResult.prepend, &usedDefaultFallback);
  if (usedDefaultFallback) {
    logger->logFallbackUsed(typeName, modeName);
  }

  // Every press plays this type's stored index, then advances it (wraps). The
  // index is kept across type switches, eggs and track ends, same as the egg
  // patternLoopIndex. Only a mode switch or a prepend window resets it (above).
  if (variantIndices[typeIndex] >= activeVariants.size()) {
    variantIndices[typeIndex] = 0;
  }
  uint8_t clip = 0;
  clipFile = "unknown.wav";
  if (!activeVariants.empty()) {
    // Logged with its folder: "new-year/01.wav" and "default/01.wav" can play in one window
    clipFile = activeVariants[variantIndices[typeIndex]];
    clip = toUnfilteredIndex(typeIndex, clipFile);
    variantIndices[typeIndex] = (variantIndices[typeIndex] + 1) % activeVariants.size();
  }

  clipMode = modeName;
  clipLengthMs = 0;

  currentState.currentTypeIndex = typeIndex;
  currentState.currentVariantIndex = clip;
  currentState.lastInteractionTime = eventTime;
  currentState.currentModeIndex = modeResult.modeFound ? modeResult.modeIndex : 0;

  request.action = PlaybackAction::START_CLIP;
  request.variantIndex = clip;
  return request;
}

void PlaybackControllerImpl::notifyClipStarted(uint32_t lengthMs) {
  const TypeContent* typeContent = contentMgr->getType(currentState.currentTypeIndex);
  if (!typeContent) return;

  clipLengthMs = lengthMs;
  currentState.isPlaying = true;
  currentState.playStartTimeMs = millis();
  logger->logPlaybackStarted(currentState.currentTypeIndex, typeContent->folderName.c_str(),
                             currentState.currentVariantIndex, clipFile.c_str(), clipMode.c_str(), lengthMs);
}

void PlaybackControllerImpl::notifyClipFailed() {
  if (currentState.currentTypeIndex == 0xFF) return;
  logger->logPlaybackEnded(currentState.currentTypeIndex, currentState.currentVariantIndex, clipFile.c_str(),
                           0, 0, EndReason::ERROR);
  currentState.isPlaying = false;
  currentState.currentTypeIndex = 0xFF;
}

void PlaybackControllerImpl::notifyClipFinished() {
  endCurrent(EndReason::DONE);
}

void PlaybackControllerImpl::endCurrent(EndReason reason) {
  if (currentEgg != EasterEggPattern::NONE) {
    logger->logEasterEggEnded(currentEgg, millis() - eggStartMs, reason);
    currentEgg = EasterEggPattern::NONE;
    return;
  }

  if (!currentState.isPlaying) return;

  logger->logPlaybackEnded(currentState.currentTypeIndex, currentState.currentVariantIndex, clipFile.c_str(),
                           millis() - currentState.playStartTimeMs, clipLengthMs, reason);
  currentState.isPlaying = false;
  currentState.currentTypeIndex = 0xFF;
}

void PlaybackControllerImpl::notifyEasterEggStarted(EasterEggPattern pattern, EggMoment at) {
  if (pattern == EasterEggPattern::NONE || !eggState) return;
  endCurrent(EndReason::EGG);

  size_t variantCount = contentMgr->getEasterEggVariants(pattern).size();
  if (variantCount == 0) return;
  uint8_t clip = eggState->patternLoopIndex[(uint8_t)pattern] % variantCount;
  const char* path = contentMgr->getEasterEggVariantPath(pattern, clip);
  if (!path) return;

  currentEgg = pattern;
  eggStartMs = millis();
  logger->logEasterEggTriggered(pattern, clip, baseName(path), at);
  eggState->patternLoopIndex[(uint8_t)pattern] = (clip + 1) % variantCount;
}

const PlaybackState& PlaybackControllerImpl::getCurrentState() const {
  return currentState;
}

uint8_t PlaybackControllerImpl::getVariantIndex(uint8_t typeIndex) const {
  return typeIndex < variantIndices.size() ? variantIndices[typeIndex] : 0;
}

void PlaybackControllerImpl::resetVariantIndex(uint8_t typeIndex) {
  if (typeIndex < variantIndices.size()) {
    variantIndices[typeIndex] = 0;
  }
}

void PlaybackControllerImpl::setVariantIndex(uint8_t typeIndex, uint8_t index) {
  if (typeIndex < variantIndices.size() && index < contentMgr->getVariantCount(typeIndex)) {
    variantIndices[typeIndex] = index;
  }
}

std::vector<std::string> PlaybackControllerImpl::getActiveVariants(uint8_t typeIndex, const char* modeName, bool prepend, bool* usedDefaultFallback) {
  if (usedDefaultFallback) *usedDefaultFallback = false;
  std::vector<std::string> result;
  const TypeContent* type = contentMgr->getType(typeIndex);
  if (!type) return result;

  std::string prefix = std::string(modeName) + "/";
  for (const auto& var : type->variants) {
    if (var.rfind(prefix, 0) == 0) { // starts with prefix
      result.push_back(var);
    }
  }

  // Add "default/" after a prepend mode, or as fallback for a mode without variants
  bool modeHasNoVariants = result.empty();
  if ((modeHasNoVariants || prepend) && strcmp(modeName, "default") != 0) {
    for (const auto& var : type->variants) {
      if (var.rfind("default/", 0) == 0) {
        result.push_back(var);
      }
    }
    if (modeHasNoVariants && !result.empty() && usedDefaultFallback) {
      *usedDefaultFallback = true;
    }
  }

  return result;
}

void PlaybackControllerImpl::resetAllOnPrependChange(time_t now) {
  bool changed = false;
  for (size_t type = 0; type < openPrependModes.size(); type++) {
    uint8_t open = configLoader->activePrependMode(type, now);
    if (open != openPrependModes[type]) {
      openPrependModes[type] = open;
      changed = true;
    }
  }
  if (changed) {
    std::fill(variantIndices.begin(), variantIndices.end(), 0);
  }
}

uint8_t PlaybackControllerImpl::toUnfilteredIndex(uint8_t typeIndex, const std::string& variant) {
  const TypeContent* type = contentMgr->getType(typeIndex);
  if (!type) return 0;
  for (size_t i = 0; i < type->variants.size(); i++) {
    if (type->variants[i] == variant) return i;
  }
  return 0;
}

const char* PlaybackControllerImpl::getLastError() const {
  return lastError;
}

void PlaybackControllerImpl::enterStandby() {
  inStandby = true;
  endCurrent(EndReason::ERROR);
  logger->logStandbyEntered();
}

void PlaybackControllerImpl::exitStandby() {
  inStandby = false;
  logger->logStandbyExited();
}

bool PlaybackControllerImpl::isInStandby() const {
  return inStandby;
}

void PlaybackControllerImpl::setEasterEggState(EasterEggState* eggState) {
  this->eggState = eggState;
}
