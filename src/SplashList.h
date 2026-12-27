#ifndef SPLASH_LIST_H
#define SPLASH_LIST_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// The lines that pass under "Hippy Safari", from /splashes.txt on the card: one per line, a line
// that starts with # is a heading. Kept in memory, so the screen never reads the card.
// Dealt like cards: all of them once in a random order, then shuffled again.
class SplashList {
public:
  static constexpr size_t MAX_FILE_BYTES = 24000;
  static constexpr size_t MAX_LETTERS = 99;

  // The lines under the heading Maintenance are a list of their own
  enum class Part { WAITING, MAINTENANCE };
  // Without any line for this part: the built-in ones (Splashes.h)
  explicit SplashList(const std::string& file = "", Part part = Part::WAITING);

  size_t count() const { return starts.size(); }
  // Valid until the list is replaced. Letters are Latin-1, as the font has them.
  const char* next(uint32_t (*random)());

private:
  std::string letters;           // Line after line, each ends with 0
  std::vector<uint16_t> starts;  // In the order they are dealt
  size_t dealt = 0;

  void read(const std::string& file, Part part);
  void add(const std::string& line);
};

#endif  // SPLASH_LIST_H
