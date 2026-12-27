#ifndef SPEECHSTRETCHER_H
#define SPEECHSTRETCHER_H

#include <cstddef>
#include <cstdint>
#include <vector>

// Makes mono speech shorter without raising the voice (WSOLA). It plays 40 ms pieces, skips the
// input between them, and joins each piece where its wave fits the one before.
class SpeechStretcher {
public:
  // 1.0 or more. Can change while a clip runs.
  void setSpeed(float speed);
  // Forget the last clip
  void reset();
  // Both add to out
  void write(const int16_t* samples, size_t count, std::vector<int16_t>& out);
  void finish(std::vector<int16_t>& out);

private:
  // Lengths in samples at 22050 Hz
  static constexpr size_t PIECE = 882;    // 40 ms
  static constexpr size_t OVERLAP = 176;  // 8 ms, blended into the next piece
  static constexpr size_t SEARCH = 330;   // 15 ms, longer than one wave of a deep voice

  static constexpr size_t COARSE = 4;     // First search looks at every 4th sample

  float likeness(const int16_t* from, size_t every) const;
  size_t bestStart(const int16_t* from) const;
  void blend(const int16_t* next, std::vector<int16_t>& out) const;

  float step = PIECE - OVERLAP;  // Input used up per piece
  float fraction = 0;
  std::vector<int16_t> input;
  std::vector<int16_t> tail;  // End of the last piece, not played yet. Empty at the start of a clip
};

#endif // SPEECHSTRETCHER_H
