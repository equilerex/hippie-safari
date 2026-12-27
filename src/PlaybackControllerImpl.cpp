#include <Arduino.h>
#include <algorithm>
#include <cstring>
#include "PlaybackControllerImpl.h"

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
  openModes.resize(typeCount, 0);
  defaultStart.resize(typeCount, 0);
  nextDefault.resize(typeCount, 0);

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

  ModeSelectionResult modeResult = configLoader->selectModeForTime(typeIndex, eventTime);
  const char* typeName = typeContent->folderName.c_str();
  const char* modeName = modeResult.modeFound ? modeResult.modeName.c_str() : "default";

  // A mode opened or closed: the clip list is different, start it from the top.
  // Its default clips go on where they were left.
  if (openModes[typeIndex] != modeResult.openModes) {
    openModes[typeIndex] = modeResult.openModes;
    defaultStart[typeIndex] = nextDefault[typeIndex];
    resetVariantIndex(typeIndex);
  }
  if (modeResult.modeFound && currentModeIndices[typeIndex] != modeResult.modeIndex) {
    currentModeIndices[typeIndex] = modeResult.modeIndex;
    logger->logModeChanged(typeName, modeName);
  }

  bool usedDefaultFallback = false;
  std::vector<std::string> activeVariants = getActiveVariants(*typeContent, modeResult, &usedDefaultFallback, defaultStart[typeIndex]);
  if (usedDefaultFallback) {
    logger->logFallbackUsed(typeName, modeName);
  }

  // Every press plays this type's stored index, then advances it (wraps). The
  // index is kept across type switches, eggs and track ends, same as the egg
  // patternLoopIndex. Only a mode that opens or closes resets it (above).
  if (variantIndices[typeIndex] >= activeVariants.size()) {
    variantIndices[typeIndex] = 0;
  }
  uint8_t clip = 0;
  clipFile = "unknown.wav";
  if (!activeVariants.empty()) {
    // Logged with its folder: "new-year/01.wav" and "default/01.wav" can play in one window
    clipFile = activeVariants[variantIndices[typeIndex]];
    clip = toUnfilteredIndex(*typeContent, clipFile);
    variantIndices[typeIndex] = (variantIndices[typeIndex] + 1) % activeVariants.size();

    std::vector<std::string> defaults = clipsOf(*typeContent, "default");
    auto played = std::find(defaults.begin(), defaults.end(), clipFile);
    if (played != defaults.end()) nextDefault[typeIndex] = (played - defaults.begin() + 1) % defaults.size();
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

const char* PlaybackControllerImpl::pickEasterEgg(EasterEggPattern pattern, time_t eventTime) {
  pickedEgg = EasterEggPattern::NONE;
  const TypeContent* egg = contentMgr->getEasterEgg(pattern);
  if (!egg || !eggState) return nullptr;

  uint8_t id = (uint8_t)pattern;
  ModeSelectionResult mode = configLoader->selectMode(*egg, eventTime);
  // Mode switched: the clip list is different, start it from the top
  if (eggState->patternModes[id] != mode.openModes) {
    eggState->patternModes[id] = mode.openModes;
    eggState->patternLoopIndex[id] = 0;
  }

  std::vector<std::string> clips = getActiveVariants(*egg, mode);
  if (clips.empty()) return nullptr;

  pickedEgg = pattern;
  eggClipCount = clips.size();
  eggClip = clips[eggState->patternLoopIndex[id] % eggClipCount];
  return contentMgr->getEasterEggVariantPath(pattern, toUnfilteredIndex(*egg, eggClip));
}

void PlaybackControllerImpl::notifyEasterEggStarted(EasterEggPattern pattern, EggMoment at) {
  if (pattern == EasterEggPattern::NONE || !eggState) return;
  endCurrent(EndReason::EGG);
  if (pickedEgg != pattern) return;
  pickedEgg = EasterEggPattern::NONE;

  uint8_t& next = eggState->patternLoopIndex[(uint8_t)pattern];
  uint8_t clip = next % eggClipCount;
  currentEgg = pattern;
  eggStartMs = millis();
  logger->logEasterEggTriggered(pattern, clip, eggClip.c_str(), at);
  next = (clip + 1) % eggClipCount;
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

// The normal clips of an egg have no folder
std::vector<std::string> PlaybackControllerImpl::clipsOf(const TypeContent& content, const std::string& modeName) {
  std::vector<std::string> clips;
  for (const auto& var : content.variants) {
    bool inFolder = var.rfind(modeName + "/", 0) == 0;
    if (inFolder || (modeName == "default" && var.find('/') == std::string::npos)) clips.push_back(var);
  }
  return clips;
}

std::vector<std::string> PlaybackControllerImpl::getActiveVariants(const TypeContent& content, const ModeSelectionResult& mode, bool* usedDefaultFallback, uint8_t firstDefault) {
  std::vector<std::string> result;
  auto add = [&](const std::string& modeName) {
    std::vector<std::string> clips = clipsOf(content, modeName);
    if (modeName == "default" && firstDefault < clips.size()) std::rotate(clips.begin(), clips.begin() + firstDefault, clips.end());
    result.insert(result.end(), clips.begin(), clips.end());
    return !clips.empty();
  };

  bool found = true;
  for (const auto& name : mode.before) found = add(name) && found;
  if (!add(mode.baseMode) && mode.baseMode != "default") {
    add("default");
    found = false;
  }
  for (const auto& name : mode.after) found = add(name) && found;
  if (usedDefaultFallback) *usedDefaultFallback = !found && !result.empty();
  return result;
}

uint8_t PlaybackControllerImpl::toUnfilteredIndex(const TypeContent& content, const std::string& variant) {
  for (size_t i = 0; i < content.variants.size(); i++) {
    if (content.variants[i] == variant) return i;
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
