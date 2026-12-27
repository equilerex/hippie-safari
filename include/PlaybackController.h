#ifndef PLAYBACKCONTROLLER_H
#define PLAYBACKCONTROLLER_H


#include <cstdint>
#include <ctime>
#include "Config.h"
#include "ContentTypes.h"
#include "PositionStore.h"

// Picks clips and tracks what is playing (one clip or one egg), so every stop
// is logged with how long it played and why it ended. The caller drives the
// audio player and reports the outcome back.
class PlaybackController {
public:
  virtual ~PlaybackController() = default;

  // Initialize state machine with content and logger references
  virtual bool initialize() = 0;

  // A click: ends what is playing (end=click) and picks the next clip.
  // Follow with notifyClipStarted() or notifyClipFailed().
  virtual PlaybackRequest handleButtonEvent(uint8_t typeIndex, time_t eventTime) = 0;
  virtual void notifyClipStarted(uint32_t lengthMs) = 0;
  virtual void notifyClipFailed() = 0;

  // The playing clip or egg reached its end
  virtual void notifyClipFinished() = 0;

  // Cut off whatever is playing. No-op when nothing is.
  virtual void endCurrent(EndReason reason) = 0;

  // The clip this egg plays next, as a full path, or nullptr if it has none now.
  // Follow with notifyEasterEggStarted() once it plays.
  virtual const char* pickEasterEgg(EasterEggPattern pattern, time_t eventTime) = 0;

  // The picked egg clip is now playing: logs it and advances that egg's clip index
  virtual void notifyEasterEggStarted(EasterEggPattern pattern, EggMoment at, bool shrug) = 0;

  virtual const PlaybackState& getCurrentState() const = 0;
  virtual uint8_t getVariantIndex(uint8_t typeIndex) const = 0;
  virtual void resetVariantIndex(uint8_t typeIndex) = 0;
  virtual void setVariantIndex(uint8_t typeIndex, uint8_t index) = 0;
  virtual const char* getLastError() const = 0;

  // Standby/recovery helpers
  virtual void enterStandby() = 0;
  virtual void exitStandby() = 0;
  virtual bool isInStandby() const = 0;

  virtual void setEasterEggState(EasterEggState* eggState) = 0;

  // Set before initialize(). Without one, every start begins at the first clips.
  virtual void setPositionStore(PositionStore* store) = 0;
};


#endif // PLAYBACKCONTROLLER_H
