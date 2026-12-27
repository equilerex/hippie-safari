#include <Arduino.h>
#include <SD.h>
#include <cstring>
#include "AudioPlayerImpl.h"
#include "../include/Config.h"

// WAV header parser — validates before decoder touches file
struct WavHeaderInfo {
  uint32_t sampleRate = 0;
  uint16_t channels = 0;
  uint16_t bitsPerSample = 0;
  uint32_t dataBytes = 0;
  uint32_t dataStart = 0;
};

static bool readU32LE(File& f, uint32_t& out) {
  uint8_t b[4];
  if (f.read(b, 4) != 4) return false;
  out = uint32_t(b[0]) | (uint32_t(b[1]) << 8) | (uint32_t(b[2]) << 16) | (uint32_t(b[3]) << 24);
  return true;
}

static bool readU16LE(File& f, uint16_t& out) {
  uint8_t b[2];
  if (f.read(b, 2) != 2) return false;
  out = uint16_t(b[0]) | (uint16_t(b[1]) << 8);
  return true;
}

static bool readFourCC(File& f, char out[5]) {
  if (f.read((uint8_t*)out, 4) != 4) return false;
  out[4] = '\0';
  return true;
}

static bool parseWavHeader(File& f, WavHeaderInfo& info) {
  f.seek(0);

  char riff[5], wave[5];
  uint32_t riffSize;

  if (!readFourCC(f, riff) || strcmp(riff, "RIFF") != 0) return false;
  if (!readU32LE(f, riffSize)) return false;
  if (!readFourCC(f, wave) || strcmp(wave, "WAVE") != 0) return false;

  bool foundFmt = false, foundData = false;

  while (f.available() && !foundData) {
    char chunkId[5];
    uint32_t chunkSize;

    if (!readFourCC(f, chunkId) || !readU32LE(f, chunkSize)) return false;

    uint32_t chunkStart = f.position();

    if (strcmp(chunkId, "fmt ") == 0) {
      uint16_t audioFormat;
      uint32_t byteRate;
      uint16_t blockAlign;

      if (!readU16LE(f, audioFormat)) return false;
      if (!readU16LE(f, info.channels)) return false;
      if (!readU32LE(f, info.sampleRate)) return false;
      if (!readU32LE(f, byteRate)) return false;
      if (!readU16LE(f, blockAlign)) return false;
      if (!readU16LE(f, info.bitsPerSample)) return false;

      // PCM only (audioFormat == 1)
      if (audioFormat != 1) return false;
      foundFmt = true;
    } else if (strcmp(chunkId, "data") == 0) {
      foundData = true;
      info.dataBytes = chunkSize;
      info.dataStart = chunkStart;
    }

    // Seek to next chunk (word-aligned)
    uint32_t nextChunk = chunkStart + chunkSize;
    if (chunkSize & 1) nextChunk++;
    f.seek(nextChunk);
  }

  if (!foundFmt || !foundData) return false;

  // Validate ESP32-safe format
  if (info.sampleRate == 0 || info.channels == 0 || info.bitsPerSample == 0) return false;
  if (info.bitsPerSample != 16) return false;
  if (info.channels > 2) return false;

  f.seek(0);
  return true;
}

AudioPlayerImpl::~AudioPlayerImpl() {
  stop();
  if (decoded) delete decoded;
  if (copier) delete copier;
  if (wav) delete wav;
  if (audioKit) delete audioKit;
}

bool AudioPlayerImpl::initialize() {
  try {
    // Create AudioBoardStream with ES8388V1 codec
    audioKit = new AudioBoardStream(AudioKitEs8388V1);
    if (!audioKit) {
      snprintf(lastError, sizeof(lastError), "Failed to allocate AudioBoardStream");
      return false;
    }

    // Configure logging
    AudioToolsLogger.begin(Serial, AudioToolsLogLevel::Warning);

    // Get default config in TX mode (output)
    auto cfg = audioKit->defaultConfig(TX_MODE);

    // SD is handled manually via SD.h/SPI
    cfg.sd_active = false;

    // Initialize audio kit
    if (!audioKit->begin(cfg)) {
      snprintf(lastError, sizeof(lastError), "audioKit->begin() failed");
      return false;
    }

    // begin() switches the amplifier on. It stays off until the first clip
    pinMode(PIN_AMP_ENABLE, OUTPUT);
    setAmp(false);

    // Set initial volume
    audioKit->setVolume(currentVolume);

    // Decoder/copier created per-file in playFile(), not here
    // Just verify audioKit is ready

    return true;
  } catch (const std::exception& e) {
    snprintf(lastError, sizeof(lastError), "Initialize exception: %s", e.what());
    return false;
  }
}

void AudioPlayerImpl::setAmp(bool on) {
  ampOn = on;
  digitalWrite(PIN_AMP_ENABLE, on ? AMP_ENABLED_STATE : !AMP_ENABLED_STATE);
}

bool AudioPlayerImpl::playFile(const char* filePath) {
  if (!audioKit) {
    snprintf(lastError, sizeof(lastError), "AudioKit not initialized");
    return false;
  }

  stop();

  // Open + validate file
  currentFile = SD.open(filePath);
  if (!currentFile || currentFile.size() == 0) {
    snprintf(lastError, sizeof(lastError), "Cannot open or empty: %s", filePath);
    Serial.print("[AUDIO] ERROR: ");
    Serial.println(lastError);
    return false;
  }

  // Parse WAV header BEFORE decoder
  WavHeaderInfo wavInfo;
  if (!parseWavHeader(currentFile, wavInfo)) {
    snprintf(lastError, sizeof(lastError), "Invalid/unsupported WAV: %s", filePath);
    Serial.print("[AUDIO] ERROR: ");
    Serial.println(lastError);
    currentFile.close();
    return false;
  }

  try {
    setAmp(true);  // First, so it is awake when the sound arrives

    // Configure audio output BEFORE decoder chain
    audio_tools::AudioInfo info(wavInfo.sampleRate, wavInfo.channels, wavInfo.bitsPerSample);
    audioKit->setAudioInfo(info);

    // Rebuild decoder chain fresh
    if (copier) {
      delete copier;
      copier = nullptr;
    }

    if (decoded) {
      decoded->end();
      delete decoded;
      decoded = nullptr;
    }

    if (wav) {
      wav->end();
      delete wav;
      wav = nullptr;
    }

    wav = new audio_tools::WAVDecoder();
    decoded = new audio_tools::EncodedAudioStream(audioKit, wav);
    copier = new audio_tools::StreamCopy(*decoded, currentFile);

    if (!wav || !decoded || !copier) {
      snprintf(lastError, sizeof(lastError), "Failed to allocate decoder");
      currentFile.close();
      return false;
    }

    // Begin playback
    decoded->begin();

    playing = true;
    gapStartMs = gapMs = 0;
    sampleRate = wavInfo.sampleRate;
    dataStart = wavInfo.dataStart;
    dataEnd = min((uint32_t)currentFile.size(), wavInfo.dataStart + wavInfo.dataBytes);
    canPlayFast = wavInfo.channels == 1;  // The card is too slow for two channels
    fast = false;
    if (speed > 1.0f) startFast();
    // At the speed it starts with, so telemetry can compare it with the time somebody listened
    durationMs = (uint32_t)((uint64_t)wavInfo.dataBytes * 1000 /
                            (wavInfo.sampleRate * wavInfo.channels * (wavInfo.bitsPerSample / 8)) / (fast ? speed : 1.0f));
    streamState.isOpen = true;
    streamState.isPlaying = true;
    streamState.currentFilePath = filePath;
    streamState.bytesRead = 0;
    streamState.totalBytes = currentFile.size();

    Serial.printf("[AUDIO] Playing: %s (%uHz %uch %ubit, %u bytes)\n", filePath,
                  wavInfo.sampleRate, wavInfo.channels, wavInfo.bitsPerSample,
                  (unsigned)currentFile.size());
    return true;
  } catch (const std::exception& e) {
    snprintf(lastError, sizeof(lastError), "playFile exception: %s", e.what());
    currentFile.close();
    playing = false;
    return false;
  }
}

void AudioPlayerImpl::stop() {
  playing = false;  // Set first so concurrent paths know playback is stopping
  fast = false;

  if (decoded) {
    try {
      decoded->end();
    } catch (...) {}
  }

  if (currentFile) {
    currentFile.close();
  }

  streamState.isOpen = false;
  streamState.isPlaying = false;
  streamState.bytesRead = 0;
}

uint32_t AudioPlayerImpl::getDurationMs() const {
  return durationMs;
}

bool AudioPlayerImpl::isPlaying() const {
  return playing;
}

bool AudioPlayerImpl::process() {
  if (!playing || !copier) {
    if (ampOn && millis() - lastPlayingMs > AMP_OFF_AFTER_MS) setAmp(false);
    return true;
  }
  // Time since the last call while a clip plays. The sound buffer runs dry when it is too long.
  if (gapStartMs) gapMs = max<uint32_t>(gapMs, millis() - gapStartMs);
  gapSinceCheckMs = max(gapSinceCheckMs, gapMs);
  struct RememberEnd {
    uint32_t& at;
    ~RememberEnd() { at = millis(); }
  } rememberEnd{gapStartMs};
  lastPlayingMs = millis();
  if (fast) return processFast();

  try {
    // Copy one chunk of audio data from file to I2S
    if (!copier->copy()) {
      // Copy returned false = end of file or error
      Serial.println("Playback complete");
      stop();
      return false;  // Playback finished
    }
    return true;  // Still playing
  } catch (const std::exception& e) {
    snprintf(lastError, sizeof(lastError), "process exception: %s", e.what());
    stop();
    return false;
  }
}

void AudioPlayerImpl::setSpeed(float newSpeed) {
  speed = newSpeed;
  stretcher.setSpeed(speed);
  if (playing && !fast && speed > 1.0f) startFast();
}

// From here to the end of the clip, also if the speed goes back to 1. A clip that is never sped
// up does not come here and plays through the decoder as always.
void AudioPlayerImpl::startFast() {
  if (!canPlayFast) return;
  if (currentFile.position() < dataStart) currentFile.seek(dataStart);
  stretcher.reset();
  stretcher.setSpeed(speed);
  ready.clear();
  sentSamples = 0;
  fastStartMs = 0;
  fellBehind = 0;
  fast = true;
}

int32_t AudioPlayerImpl::aheadMs() const {
  return (int32_t)(sentSamples * 1000 / sampleRate) - (int32_t)(millis() - fastStartMs);
}

bool AudioPlayerImpl::needsTime() const {
  return fast && (!fastStartMs || aheadMs() < FAST_AHEAD_MS - 10);
}

// At speed 2 the card is busy 76 % of the time. So this reads until the sound is well ahead, but
// not more than 3 pieces (27 ms) in a row, or a quick press is missed.
bool AudioPlayerImpl::processFast() {
  static int16_t piece[512];

  for (uint8_t reads = 0; reads < 3; reads++) {
    if (fastStartMs) {
      int32_t ahead = aheadMs();
      if (ahead > FAST_AHEAD_MS) return true;
      if (ahead < 0) {
        fellBehind++;
        fastStartMs = 0;
        sentSamples = 0;
      }
    }

    uint32_t position = currentFile.position();
    size_t wanted = position < dataEnd ? min((uint32_t)sizeof(piece), dataEnd - position) : 0;
    size_t bytes = wanted ? currentFile.read((uint8_t*)piece, wanted) : 0;
    bool ended = bytes < 2 || bytes > wanted;  // A failed read is -1
    if (ended) stretcher.finish(ready);
    else stretcher.write(piece, bytes / 2, ready);

    // Two pieces before the first sound, one lasts only as long as reading the next
    if (ended || fastStartMs || ready.size() * 1000 / sampleRate > FAST_AHEAD_MS) {
      if (!fastStartMs) fastStartMs = millis();
      const uint8_t* data = (const uint8_t*)ready.data();
      size_t left = ready.size() * sizeof(int16_t);
      while (left > 0) {
        size_t written = audioKit->write(data, left);
        if (written == 0) break;
        data += written;
        left -= written;
      }
      sentSamples += ready.size();
      ready.clear();
    }
    if (ended) {
      Serial.printf("Playback complete, fell behind %u times\n", (unsigned)fellBehind);
      stop();
      return false;
    }
  }
  return true;
}

void AudioPlayerImpl::setVolume(float vol) {
  if (vol < 0.0f) vol = 0.0f;
  if (vol > 1.0f) vol = 1.0f;

  currentVolume = vol;
  if (audioKit) {
    audioKit->setVolume(vol);
  }
}

float AudioPlayerImpl::getVolume() const {
  return currentVolume;
}

const AudioStreamState& AudioPlayerImpl::getStreamState() const {
  return streamState;
}

bool AudioPlayerImpl::isHealthy() const {
  return audioKit != nullptr;
}

const char* AudioPlayerImpl::getLastError() const {
  return lastError;
}
