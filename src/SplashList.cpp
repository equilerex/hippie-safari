#include "SplashList.h"
#include <strings.h>
#include <algorithm>
#include <random>
#include <utility>
#include "Splashes.h"

// What phones type for ' " and -, and the letters of Western European languages. The font has no others.
static char toLatin1(uint32_t code) {
  switch (code) {
    case 0x00A0: return ' ';
    case 0x2018: case 0x2019: return '\'';
    case 0x201C: case 0x201D: case 0x201E: return '"';
    case 0x2013: case 0x2014: return '-';
  }
  bool shown = (code >= 0x20 && code < 0x7F) || (code > 0xA0 && code <= 0xFF);
  return shown ? (char)code : 0;
}

static std::string inLatin1(const std::string& utf8) {
  std::string out;
  for (size_t i = 0; i < utf8.size();) {
    unsigned char first = utf8[i++];
    int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
    uint32_t code = more ? first & (0x3F >> more) : first < 0x80 ? first : 0;
    for (; more && i < utf8.size() && ((unsigned char)utf8[i] & 0xC0) == 0x80; more--) code = code << 6 | (utf8[i++] & 0x3F);
    if (code == 0x2026) out += "...";
    else if (char letter = more ? 0 : toLatin1(code == '\t' ? ' ' : code)) out += letter;
  }
  size_t from = out.find_first_not_of(' '), to = out.find_last_not_of(' ');
  return from == std::string::npos ? "" : out.substr(from, to - from + 1);
}

SplashList::SplashList(const std::string& file, Part part) {
  read(file, part);
  if (!starts.empty()) return;
  if (part == Part::MAINTENANCE) {
    for (const char* line : MAINTENANCE_SPLASHES) add(line);
  } else {
    for (const char* line : SPLASHES) add(line);
  }
}

static bool isMaintenance(const std::string& heading) {
  size_t from = heading.find_first_not_of("# ");
  return from != std::string::npos && strcasecmp(heading.c_str() + from, "maintenance") == 0;
}

void SplashList::read(const std::string& file, Part part) {
  bool wanted = part == Part::WAITING;
  for (size_t from = 0; from < file.size();) {
    size_t to = file.find('\n', from);
    if (to == std::string::npos) to = file.size();
    std::string line = inLatin1(file.substr(from, to - from));
    from = to + 1;
    if (line[0] == '#') wanted = isMaintenance(line) == (part == Part::MAINTENANCE);
    if (line.empty() || line[0] == '#' || !wanted) continue;
    if (letters.size() + line.size() > MAX_FILE_BYTES) return;
    add(line.substr(0, MAX_LETTERS));
  }
}

void SplashList::add(const std::string& line) {
  starts.push_back(letters.size());
  letters.append(line.c_str(), line.size() + 1);
}

void SplashList::resume(uint32_t newSeed, uint32_t newPosition) {
  seed = newSeed;
  dealt = newPosition;
  shuffled = false;
}

void SplashList::shuffle(uint32_t round) {
  uint16_t last = starts[starts.size() - 1];
  bool goesOn = shuffled;
  std::sort(starts.begin(), starts.end());
  std::minstd_rand random((seed + round * 7919) % 2147483646 + 1);
  random.discard(3);  // Neighbouring seeds begin alike
  for (size_t left = starts.size(); left > 1; left--) std::swap(starts[left - 1], starts[random() % left]);
  if (goesOn && starts.size() > 1 && starts[0] == last) std::swap(starts.front(), starts.back());  // Not twice in a row
  shuffled = true;
}

const char* SplashList::next() {
  uint32_t place = dealt % starts.size();
  if (place == 0 || !shuffled) shuffle(dealt / starts.size());
  dealt++;
  return letters.c_str() + starts[place];
}
