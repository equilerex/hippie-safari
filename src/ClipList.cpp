#include "ClipList.h"
#include "ModeConfigParser.h"

EasterEggPattern eggPatternOf(const std::string& folderName) {
  for (uint8_t id = 1; id < EASTER_EGG_PATTERN_COUNT; id++) {
    if (folderName == getEasterEggPatternName((EasterEggPattern)id)) return (EasterEggPattern)id;
  }
  return EasterEggPattern::NONE;
}

void ClipList::add(const std::string& line) {
  if (line.size() < 3 || line[1] != '\t') return;
  std::string rest = line.substr(2);

  if (line[0] == 'T') {
    TypeContent type;
    type.typeIndex = typeFolders++;
    type.folderName = rest;
    types.push_back(type);
    in = In::TYPE;
    return;
  }
  if (line[0] == 'E') {
    egg = eggPatternOf(rest);
    in = egg == EasterEggPattern::NONE ? In::NOTHING : In::EGG;
    if (in == In::NOTHING) return;
    TypeContent content;
    content.typeIndex = 0xFF;
    content.folderName = rest;
    eggs[egg] = content;
    return;
  }

  if (in == In::NOTHING) return;
  TypeContent& folder = in == In::TYPE ? types.back() : eggs[egg];
  if (line[0] == 'V') folder.variants.push_back(rest);
  if (line[0] == 'M' && folder.modes.size() < MAX_MODES_PER_TYPE) {
    size_t tab = rest.find('\t');
    if (tab == std::string::npos) return;
    ModeConfig mode;
    if (parseModeConfigJson(rest.c_str() + tab + 1, rest.substr(0, tab).c_str(), mode)) folder.modes.push_back(mode);
  }
}

void ClipList::finish() {
  std::vector<TypeContent> withClips;
  for (TypeContent& type : types) {
    if (!type.variants.empty()) withClips.push_back(std::move(type));
  }
  types.swap(withClips);
  for (auto it = eggs.begin(); it != eggs.end();) {
    if (it->second.variants.empty()) it = eggs.erase(it);
    else ++it;
  }
  in = In::NOTHING;
}

void LineHash::add(const std::string& line) {
  for (char c : line) hash = (hash ^ (uint8_t)c) * 16777619u;
  hash = (hash ^ (uint8_t)'\n') * 16777619u;
}
