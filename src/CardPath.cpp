#include <cstring>
#include <strings.h>
#include "CardPath.h"
#include "../include/Config.h"

namespace CardPath {

constexpr size_t MAX_NAME_BYTES = 90;   // A log line keeps 96 of "folder/name.wav"
constexpr size_t MAX_PATH_BYTES = 200;  // The clip paths are built in 256

template <typename Rule>
static bool everyName(const std::string& path, Rule rule) {
  if (path.empty() || path[0] != '/') return false;
  size_t start = 1;
  while (true) {
    size_t end = path.find('/', start);
    std::string name = path.substr(start, end == std::string::npos ? end : end - start);
    if (name.empty() || name == "." || name == ".." || !rule(name)) return false;
    if (end == std::string::npos) return true;
    start = end + 1;
  }
}

static bool hasOnlyPlainCharacters(const std::string& name) {
  for (unsigned char c : name) {
    if (c < 0x20 || c == 0x7F || strchr("\\:*?\"<>|", c)) return false;
  }
  return true;
}

bool isSafe(const std::string& path) {
  return path == "/" || everyName(path, hasOnlyPlainCharacters);
}

bool isGoodNewPath(const std::string& path) {
  return path.size() <= MAX_PATH_BYTES && everyName(path, [](const std::string& name) {
    return name.size() <= MAX_NAME_BYTES && name.front() != ' ' && name.back() != ' ' && name.back() != '.' &&
           hasOnlyPlainCharacters(name);
  });
}

bool isSame(const std::string& a, const std::string& b) {
  return strcasecmp(a.c_str(), b.c_str()) == 0;
}

bool isInside(const std::string& path, const std::string& folder) {
  std::string start = folder == "/" ? folder : folder + "/";
  return path.size() > start.size() && strncasecmp(path.c_str(), start.c_str(), start.size()) == 0;
}

bool isProtected(const std::string& path) {
  static const char* const KEPT[] = {
      "/", PATH_AUDIO_ROOT, PATH_TYPES_ROOT, PATH_EASTER_EGG, PATH_LOGS_ROOT, TRASH, UPLOAD, CHANGES, CLIP_LIST,
      "/logs/index.html", "/logs/highcharts.js", "/logs/heatmap.js", "/logs/camp.webp", "/logs/keymap.json"};
  for (const char* kept : KEPT) {
    if (isSame(path, kept)) return true;
  }
  return false;
}

bool canMove(const std::string& from, const std::string& to) {
  return isSafe(from) && isGoodNewPath(to) && !isProtected(from) && !isProtected(to) && !isInside(to, from);
}

bool needsRestart(const std::string& path) {
  return isInside(path, PATH_AUDIO_ROOT) || isSame(path, SETTINGS);
}

bool isTimeConfig(const std::string& path) {
  return isInside(path, PATH_AUDIO_ROOT) && isSame(nameOf(path), CONFIG_FILENAME);
}

std::string nameOf(const std::string& path) {
  return path.substr(path.rfind('/') + 1);
}

}  // namespace CardPath
