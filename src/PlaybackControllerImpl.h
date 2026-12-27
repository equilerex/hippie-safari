#ifndef PLAYBACKCONTROLLERIMPL_H
#define PLAYBACKCONTROLLERIMPL_H


#include <vector>
#include <string>
#include <cstdint>
#include <ctime>
#include "../include/PlaybackController.h"
#include "../include/ContentManager.h"
#include "../include/ConfigLoader.h"
#include "../include/PlaybackLogger.h"

class PlaybackControllerImpl : public PlaybackController {
private:
  ContentManager* contentMgr = nullptr;
  ConfigLoader* configLoader = nullptr;
  PlaybackLogger* logger = nullptr;
  EasterEggState* eggState = nullptr;

  PlaybackState currentState;
  std::vector<uint8_t> variantIndices;  // Per-type index storage
  std::vector<uint8_t> currentModeIndices;  // Per-type current mode
  std::vector<uint32_t> openModes;     // Per-type ModeSelectionResult::openModes at the last click
  std::vector<uint8_t> nextDefault;    // Per-type default clip that comes after the last one played
  std::vector<uint8_t> defaultStart;   // nextDefault when the clip list last changed: the default clips start there
  bool inStandby = false;
  char lastError[256] = {0};

  // The clip picked by the last click (pending until notifyClipStarted)
  std::string clipFile;
  std::string clipMode;
  uint32_t clipLengthMs = 0;
  EasterEggPattern currentEgg = EasterEggPattern::NONE;  // Playing egg, if any
  uint32_t eggStartMs = 0;

  // The egg clip picked last (pending until notifyEasterEggStarted)
  EasterEggPattern pickedEgg = EasterEggPattern::NONE;
  std::string eggClip;
  size_t eggClipCount = 0;

public:
  PlaybackControllerImpl(ContentManager* contentMgr, ConfigLoader* configLoader, PlaybackLogger* logger)
    : contentMgr(contentMgr), configLoader(configLoader), logger(logger) {}

  ~PlaybackControllerImpl() override = default;

  bool initialize() override;
  PlaybackRequest handleButtonEvent(uint8_t typeIndex, time_t eventTime) override;
  void notifyClipStarted(uint32_t lengthMs) override;
  void notifyClipFailed() override;
  void notifyClipFinished() override;
  void endCurrent(EndReason reason) override;
  const char* pickEasterEgg(EasterEggPattern pattern, time_t eventTime) override;
  void notifyEasterEggStarted(EasterEggPattern pattern, EggMoment at) override;
  const PlaybackState& getCurrentState() const override;
  uint8_t getVariantIndex(uint8_t typeIndex) const override;
  void resetVariantIndex(uint8_t typeIndex) override;
  void setVariantIndex(uint8_t typeIndex, uint8_t index) override;
  const char* getLastError() const override;
  void enterStandby() override;
  void exitStandby() override;
  bool isInStandby() const override;
  void setEasterEggState(EasterEggState* eggState) override;

private:
  // The clips that play in this selection, in order. usedDefaultFallback
  // (optional) is set true when a chosen mode had no variants.
  // Default variants are in "default/", or in no folder at all (easter eggs).
  static std::vector<std::string> getActiveVariants(const TypeContent& content, const ModeSelectionResult& mode, bool* usedDefaultFallback = nullptr, uint8_t firstDefault = 0);
  static std::vector<std::string> clipsOf(const TypeContent& content, const std::string& modeName);
  static uint8_t toUnfilteredIndex(const TypeContent& content, const std::string& variant);
};


#endif // PLAYBACKCONTROLLERIMPL_H
