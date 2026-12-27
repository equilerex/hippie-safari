#ifndef AUDIOPLAYER_H
#define AUDIOPLAYER_H


#include <cstdint>
#include "Config.h"
#include "ContentTypes.h"

class IAudioPlayer {
public:
  virtual ~IAudioPlayer() = default;

  // Initialize I2S, codec, and amplifier
  virtual bool initialize() = 0;

  // Start playing a WAV file from SD
  virtual bool playFile(const char* filePath) = 0;

  // Stop current playback
  virtual void stop() = 0;

  // Length of the clip last started, 0 if unknown
  virtual uint32_t getDurationMs() const = 0;

  // Check if currently playing
  virtual bool isPlaying() const = 0;

  // Process playback: copy audio data from file to I2S output
  // Call in main loop every cycle
  virtual bool process() = 0;

  // Set volume (0.0 to 1.0)
  virtual void setVolume(float vol) = 0;

  // How fast clips play, 1.0 to 2.0, without a higher voice. Works on a playing clip too
  virtual void setSpeed(float) {}

  // The loop must not rest then, see main.cpp
  virtual bool isPlayingFast() const { return false; }

  // A fast clip that has to read more before anything else may use the card
  virtual bool needsTime() const { return false; }

  // Get current volume
  virtual float getVolume() const = 0;

  // Get current stream state
  virtual const AudioStreamState& getStreamState() const = 0;

  // Check if codec is healthy (can add diagnostics later)
  virtual bool isHealthy() const = 0;

  // Get last playback error
  virtual const char* getLastError() const = 0;
};


#endif // AUDIOPLAYER_H
