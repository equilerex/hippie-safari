#ifndef AUDIOPLAYERIMPL_H
#define AUDIOPLAYERIMPL_H


#include <cstdint>
#include <vector>
#include <SD.h>
#include "AudioTools.h"
#include "AudioTools/AudioLibs/AudioBoardStream.h"
#include "AudioTools/AudioCodecs/CodecWAV.h"
#include "../include/AudioPlayer.h"
#include "../include/Config.h"
#include "SpeechStretcher.h"

using namespace audio_tools;

class AudioPlayerImpl : public IAudioPlayer {
private:
  audio_tools::AudioBoardStream* audioKit = nullptr;
  File currentFile;
  audio_tools::WAVDecoder* wav = nullptr;  // Fresh decoder per file
  audio_tools::EncodedAudioStream* decoded = nullptr;
  audio_tools::StreamCopy* copier = nullptr;
  bool playing = false;
  bool ampOn = false;
  uint32_t lastPlayingMs = 0;
  uint32_t gapStartMs = 0;
  uint32_t gapMs = 0;
  uint32_t gapSinceCheckMs = 0;
  uint32_t durationMs = 0;
  float currentVolume = DEFAULT_VOLUME_PERCENT / 100.0f;
  char lastError[256] = {0};
  AudioStreamState streamState;

  // Faster than recorded
  static constexpr int32_t FAST_AHEAD_MS = 50;  // The sound chip holds about 70
  float speed = 1.0f;
  bool fast = false;
  bool canPlayFast = false;
  uint32_t sampleRate = 0;
  uint32_t dataStart = 0;
  uint32_t dataEnd = 0;
  uint32_t fastStartMs = 0;  // 0: nothing sent yet
  uint64_t sentSamples = 0;
  uint32_t fellBehind = 0;
  SpeechStretcher stretcher;
  std::vector<int16_t> ready;  // Stretched, not sent yet

  void setAmp(bool on);
  void startFast();
  bool processFast();
  int32_t aheadMs() const;  // How long the sound goes on without us

public:
  AudioPlayerImpl() = default;
  ~AudioPlayerImpl() override;

  bool initialize() override;
  bool playFile(const char* filePath) override;
  void stop() override;
  uint32_t getDurationMs() const override;
  bool isPlaying() const override;
  bool process() override;
  void setVolume(float vol) override;
  void setSpeed(float speed) override;
  bool isPlayingFast() const override { return fast; }
  // In the clip that plays or played last
  uint32_t longestGapMs() const { return gapMs; }
  // In all clips since the last call
  uint32_t takeLongestGapMs() {
    uint32_t longest = gapSinceCheckMs;
    gapSinceCheckMs = 0;
    return longest;
  }
  bool needsTime() const override;
  float getVolume() const override;
  const AudioStreamState& getStreamState() const override;
  bool isHealthy() const override;
  const char* getLastError() const override;
};


#endif // AUDIOPLAYERIMPL_H
