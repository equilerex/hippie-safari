#ifndef CLIP_LIST_H
#define CLIP_LIST_H

#include <map>
#include <string>
#include <vector>
#include "../include/ContentTypes.h"

// Every clip and time window of a card, read from text lines with tabs between the parts:
//   T  01_intro               a button folder
//   E  SOS_MORSE              an easter egg folder
//   V  default/01.wav         a clip in the folder above
//   M  new-year  {...}        config.json of a mode folder in the folder above, on one line
// CardScanner makes the lines from the card. The box keeps them in a file to start faster.
class ClipList {
public:
  std::vector<TypeContent> types;
  std::map<EasterEggPattern, TypeContent> eggs;

  void add(const std::string& line);
  // Call after the last line. Folders without clips are dropped.
  void finish();

private:
  enum class In { NOTHING, TYPE, EGG };
  In in = In::NOTHING;
  EasterEggPattern egg = EasterEggPattern::NONE;
  uint8_t typeFolders = 0;
};

EasterEggPattern eggPatternOf(const std::string& folderName);

// FNV-1a over all lines. Another value is another card.
class LineHash {
public:
  void add(const std::string& line);
  uint32_t value() const { return hash; }

private:
  uint32_t hash = 2166136261u;
};

#endif  // CLIP_LIST_H
