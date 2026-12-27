#include <Arduino.h>
#include <algorithm>
#include <cstring>
#include "CardScanner.h"
#include "ClipList.h"
#include "ModeConfigParser.h"
#include "../include/Config.h"

constexpr int NAMES_PER_STEP = 4;
constexpr size_t MAX_CONFIG_BYTES = 8192;

bool CardScanner::step(const LineSink& out) {
  if (stage == Stage::DONE) return false;

  if (!listing) {
    clips.clear();
    folders.clear();
    dir = SD.open(pathToList().c_str());
    listing = dir && dir.isDirectory();
    if (!listing) onListed(out);
    return stage != Stage::DONE;
  }

  // Names only. openNextFile() opens every clip and searches the folder from the top for
  // each, which took over a minute with 600 clips.
  for (int i = 0; i < NAMES_PER_STEP; i++) {
    bool isDirectory = false;
    auto path = dir.getNextFileName(&isDirectory);
    if (path.length() == 0) {
      dir.close();
      listing = false;
      std::sort(clips.begin(), clips.end());
      onListed(out);
      break;
    }
    const char* slash = strrchr(path.c_str(), '/');
    std::string name = slash ? slash + 1 : path.c_str();
    if (isDirectory) folders.push_back(name);
    else if (isClipFileName(name.c_str())) clips.push_back(name);
  }
  return stage != Stage::DONE;
}

uint8_t CardScanner::percent() const {
  if (stage == Stage::DONE) return 100;
  return contentFolders.empty() ? 0 : current * 100 / contentFolders.size();
}

std::string CardScanner::contentPath() const {
  const Folder& folder = contentFolders[current];
  return std::string(folder.kind == 'T' ? PATH_TYPES_ROOT : PATH_EASTER_EGG) + "/" + folder.name;
}

std::string CardScanner::pathToList() const {
  if (stage == Stage::TYPES) return PATH_TYPES_ROOT;
  if (stage == Stage::EGGS) return PATH_EASTER_EGG;
  return stage == Stage::FOLDER ? contentPath() : contentPath() + "/" + modes[mode];
}

void CardScanner::onListed(const LineSink& out) {
  if (stage == Stage::TYPES) {
    std::sort(folders.begin(), folders.end());
    if (folders.size() > MAX_BUTTON_TYPES) folders.resize(MAX_BUTTON_TYPES);
    for (const std::string& name : folders) contentFolders.push_back({'T', name});
    stage = Stage::EGGS;
    return;
  }
  if (stage == Stage::EGGS) {
    std::sort(folders.begin(), folders.end());
    for (const std::string& name : folders) {
      if (eggPatternOf(name) != EasterEggPattern::NONE) contentFolders.push_back({'E', name});
    }
    stage = contentFolders.empty() ? Stage::DONE : Stage::FOLDER;
    return;
  }

  if (stage == Stage::FOLDER) {
    const Folder& folder = contentFolders[current];
    out(std::string(1, folder.kind) + "\t" + folder.name);
    // Clips beside the mode folders are the normal ones of an egg. A button has them in default/
    if (folder.kind == 'E') {
      for (const std::string& clip : clips) out("V\t" + clip);
    }
    modes = folders;
    mode = 0;
    stage = Stage::MODE;
    if (modes.empty()) nextMode();
    return;
  }

  for (const std::string& clip : clips) out("V\t" + modes[mode] + "/" + clip);  // "default/01.wav"
  if (modes[mode] != "default") sendModeConfig(out);  // default plays without a config
  mode++;
  nextMode();
}

void CardScanner::nextMode() {
  if (mode < modes.size()) return;
  current++;
  stage = current < contentFolders.size() ? Stage::FOLDER : Stage::DONE;
}

void CardScanner::sendModeConfig(const LineSink& out) const {
  File file = SD.open((contentPath() + "/" + modes[mode] + "/" + CONFIG_FILENAME).c_str());
  if (!file) return;
  size_t size = file.size();
  if (size > 0 && size <= MAX_CONFIG_BYTES) {
    std::string json(size, ' ');
    json.resize(file.read((uint8_t*)&json[0], size));
    for (char& c : json) {
      if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    }
    out("M\t" + modes[mode] + "\t" + json);
  }
  file.close();
}
