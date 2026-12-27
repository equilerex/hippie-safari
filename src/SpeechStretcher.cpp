#include "SpeechStretcher.h"
#include <algorithm>

// C++14 needs these outside the class too
constexpr size_t SpeechStretcher::PIECE;
constexpr size_t SpeechStretcher::OVERLAP;
constexpr size_t SpeechStretcher::SEARCH;
constexpr size_t SpeechStretcher::COARSE;

void SpeechStretcher::setSpeed(float speed) {
  step = std::max(1.0f, speed) * (PIECE - OVERLAP);
}

void SpeechStretcher::reset() {
  input.clear();
  tail.clear();
  fraction = 0;
}

// How much the wave at from looks like the tail. every: compare only one sample in so many
float SpeechStretcher::likeness(const int16_t* from, size_t every) const {
  int32_t match = 0, energy = 1;
  for (size_t i = 0; i < OVERLAP; i += every) {
    match += (from[i] * tail[i]) >> 8;
    energy += (from[i] * from[i]) >> 8;
  }
  return (float)match * (match < 0 ? -match : match) / energy;
}

// Where the wave looks most like the tail. Roughly first, then exactly around the best place:
// trying every sample took the board 7 ms per piece.
size_t SpeechStretcher::bestStart(const int16_t* from) const {
  size_t best = 0;
  float bestScore = -1e30f;
  auto consider = [&](size_t start, size_t every) {
    float score = likeness(from + start, every);
    if (score > bestScore) {
      bestScore = score;
      best = start;
    }
  };
  for (size_t start = 0; start < SEARCH; start += COARSE) consider(start, COARSE);
  size_t first = best < COARSE ? 0 : best - COARSE + 1, last = std::min(best + COARSE, SEARCH);
  bestScore = -1e30f;
  for (size_t start = first; start < last; start++) consider(start, 1);
  return best;
}

void SpeechStretcher::blend(const int16_t* next, std::vector<int16_t>& out) const {
  for (size_t i = 0; i < OVERLAP; i++) {
    out.push_back((tail[i] * (int32_t)(OVERLAP - i) + next[i] * (int32_t)i) / (int32_t)OVERLAP);
  }
}

void SpeechStretcher::write(const int16_t* samples, size_t count, std::vector<int16_t>& out) {
  input.insert(input.end(), samples, samples + count);

  size_t used = 0;
  while (true) {
    size_t skip = (size_t)(step + fraction);
    if (input.size() - used < std::max(SEARCH + PIECE, skip)) break;

    const int16_t* piece = &input[used];
    if (tail.empty()) {
      out.insert(out.end(), piece, piece + PIECE - OVERLAP);
    } else {
      piece += bestStart(piece);
      blend(piece, out);
      out.insert(out.end(), piece + OVERLAP, piece + PIECE - OVERLAP);
    }
    tail.assign(piece + PIECE - OVERLAP, piece + PIECE);
    fraction = step + fraction - skip;
    used += skip;
  }
  input.erase(input.begin(), input.begin() + used);
}

// The last bit is shorter than a piece and plays at normal speed
void SpeechStretcher::finish(std::vector<int16_t>& out) {
  size_t rest = 0;
  if (!tail.empty() && input.size() >= OVERLAP) {
    blend(input.data(), out);
    rest = OVERLAP;
  } else {
    out.insert(out.end(), tail.begin(), tail.end());
    if (!tail.empty()) rest = input.size();
  }
  out.insert(out.end(), input.begin() + rest, input.end());
  reset();
}
