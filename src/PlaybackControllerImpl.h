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
  std::vector<uint8_t> openPrependModes;  // Per-type open prepend mode at the last click, 0 = none
  bool inStandby = false;
  char lastError[256] = {0};

  // The clip picked by the last click (pending until notifyClipStarted)
  std::string clipFile;
  std::string clipMode;
  uint32_t clipLengthMs = 0;
  EasterEggPattern currentEgg = EasterEggPattern::NONE;  // Playing egg, if any
  uint32_t eggStartMs = 0;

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
  // Active mode variant filtering. usedDefaultFallback (optional) is set true
  // when modeName had no variants and the "default/" variants were returned.
  // prepend: the mode's variants first, then the "default/" ones.
  std::vector<std::string> getActiveVariants(uint8_t typeIndex, const char* modeName, bool prepend, bool* usedDefaultFallback = nullptr);
  // Every type starts over when any type's prepend window opened or closed
  void resetAllOnPrependChange(time_t now);
  uint8_t toUnfilteredIndex(uint8_t typeIndex, const std::string& variant);
};


#endif // PLAYBACKCONTROLLERIMPL_H
