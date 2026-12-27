#include <Arduino.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "PlaybackControllerImpl.h"

// Keys of PositionStore. A button is known by its folder name, so it keeps its place when others are added.
static std::string typeKey(const std::string& folderName) {
  uint32_t hash = 2166136261u;
  for (char c : folderName) hash = (hash ^ (uint8_t)c) * 16777619u;
  char key[16];
  snprintf(key, sizeof(key), "t%08lx", (unsigned long)hash);
  return key;
}

static std::string eggKey(uint8_t id) {
  return "e" + std::to_string(id);
}

static std::vector<std::string> splitLines(const std::string& text) {
  std::vector<std::string> parts;
  for (size_t from = 0;;) {
    size_t end = text.find('\n', from);
    parts.push_back(text.substr(from, end - from));
    if (end == std::string::npos) return parts;
    from = end + 1;
  }
}

static uint8_t indexOf(const std::vector<std::string>& clips, const std::string& name, uint8_t otherwise) {
  auto found = std::find(clips.begin(), clips.end(), name);
  if (found != clips.end()) return found - clips.begin();
  return otherwise < clips.size() ? otherwise : 0;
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

  // All start at 0, loadPositions() puts them where they were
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

  resumeClip.assign(typeCount, "");
  if (positions) loadPositions();
  return true;
}

void PlaybackControllerImpl::loadPositions() {
  for (uint8_t type = 0; type < variantIndices.size(); type++) {
    const TypeContent& content = *contentMgr->getType(type);
    std::vector<std::string> saved = splitLines(positions->load(typeKey(content.folderName)));
    if (saved.size() != 5) continue;
    openModes[type] = strtoul(saved[0].c_str(), nullptr, 10);
    variantIndices[type] = atoi(saved[1].c_str());
    resumeClip[type] = saved[2];
    std::vector<std::string> defaults = clipsOf(content, "default");
    nextDefault[type] = indexOf(defaults, saved[3], 0);
    defaultStart[type] = indexOf(defaults, saved[4], 0);
  }

  if (!eggState) return;
  for (uint8_t id = 1; id < EASTER_EGG_PATTERN_COUNT; id++) {
    std::vector<std::string> saved = splitLines(positions->load(eggKey(id)));
    if (saved.size() != 3) continue;
    eggState->patternModes[id] = strtoul(saved[0].c_str(), nullptr, 10);
    eggState->patternLoopIndex[id] = atoi(saved[1].c_str());
    resumeEggClip[id] = saved[2];
  }
}

// Called when the next clip is already chosen and no sound plays yet: writing flash can stall the audio
void PlaybackControllerImpl::savePosition(uint8_t typeIndex, const std::vector<std::string>& activeVariants) {
  const TypeContent& content = *contentMgr->getType(typeIndex);
  std::vector<std::string> defaults = clipsOf(content, "default");
  auto defaultName = [&](uint8_t index) { return index < defaults.size() ? defaults[index] : std::string(); };
  positions->save(typeKey(content.folderName),
                  std::to_string(openModes[typeIndex]) + "\n" + std::to_string(variantIndices[typeIndex]) + "\n" +
                      activeVariants[variantIndices[typeIndex]] + "\n" + defaultName(nextDefault[typeIndex]) + "\n" +
                      defaultName(defaultStart[typeIndex]));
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
    resumeClip[typeIndex].clear();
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
  if (!resumeClip[typeIndex].empty()) {
    variantIndices[typeIndex] = indexOf(activeVariants, resumeClip[typeIndex], variantIndices[typeIndex]);
    resumeClip[typeIndex].clear();
  }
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
    if (positions) savePosition(typeIndex, activeVariants);
  }

  clipMode = modeName;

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

  currentState.isPlaying = true;
  currentState.playStartTimeMs = millis();
  logger->logPlaybackStarted(currentState.currentTypeIndex, typeContent->folderName.c_str(), clipFile.c_str(),
                             clipMode.c_str(), lengthMs);
}

void PlaybackControllerImpl::notifyClipFailed() {
  if (currentState.currentTypeIndex == 0xFF) return;
  logger->logPlaybackFailed(currentState.currentTypeIndex, clipFile.c_str());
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

  logger->logPlaybackEnded(millis() - currentState.playStartTimeMs, reason);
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
    resumeEggClip[id].clear();
  }

  std::vector<std::string> clips = getActiveVariants(*egg, mode);
  if (clips.empty()) return nullptr;

  if (!resumeEggClip[id].empty()) {
    eggState->patternLoopIndex[id] = indexOf(clips, resumeEggClip[id], eggState->patternLoopIndex[id]);
    resumeEggClip[id].clear();
  }

  pickedEgg = pattern;
  eggClipCount = clips.size();
  eggClipAfter = clips[(eggState->patternLoopIndex[id] % eggClipCount + 1) % eggClipCount];
  eggClip = clips[eggState->patternLoopIndex[id] % eggClipCount];
  return contentMgr->getEasterEggVariantPath(pattern, toUnfilteredIndex(*egg, eggClip));
}

void PlaybackControllerImpl::notifyEasterEggStarted(EasterEggPattern pattern, EggMoment at, bool shrug) {
  if (pattern == EasterEggPattern::NONE || !eggState) return;
  endCurrent(EndReason::EGG);
  if (pickedEgg != pattern) return;
  pickedEgg = EasterEggPattern::NONE;

  uint8_t& next = eggState->patternLoopIndex[(uint8_t)pattern];
  currentEgg = pattern;
  eggStartMs = millis();
  logger->logEasterEggTriggered(pattern, eggClip.c_str(), at, shrug);
  next = (next % eggClipCount + 1) % eggClipCount;
  if (positions) {
    uint8_t id = (uint8_t)pattern;
    positions->save(eggKey(id), std::to_string(eggState->patternModes[id]) + "\n" + std::to_string(next) + "\n" + eggClipAfter);
  }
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
