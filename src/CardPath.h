#ifndef CARD_PATH_H
#define CARD_PATH_H

#include <string>

// What the files page may do to which path. Pure text rules, tested on the host.
namespace CardPath {

constexpr const char* UPLOAD = "/upload.part";
constexpr const char* TRASH = "/trash";
constexpr const char* CHANGES = "/card-changes.txt";
constexpr const char* CLIP_LIST = "/clip-list.txt";
constexpr const char* SETTINGS = "/safari-conf.json";
constexpr const char* SPLASHES_FILE = "/splashes.txt";

// Absolute, no "." or "..", no empty part. Enough to read a file that is there, "/" included.
bool isSafe(const std::string& path);
// For a name that is being made: also what FAT, Windows and the telemetry can hold
bool isGoodNewPath(const std::string& path);
// The card ignores upper and lower case
bool isSame(const std::string& a, const std::string& b);
bool isInside(const std::string& path, const std::string& folder);
// The box or its dashboard cannot do without it, or writes it itself
bool isProtected(const std::string& path);
// FatFs does not notice a folder that is moved into itself. It would be lost with everything in it.
bool canMove(const std::string& from, const std::string& to);
// The box reads it only when it starts
bool needsRestart(const std::string& path);
bool isTimeConfig(const std::string& path);
std::string nameOf(const std::string& path);

}  // namespace CardPath

#endif  // CARD_PATH_H
