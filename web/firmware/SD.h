// Browser stand-in for <SD.h>: an in-memory tree filled from the manifest.
// Clips are empty files (the page plays them). config.json and safari-conf.json
// carry their text so the firmware parses them itself.
#ifndef WEB_SD_H
#define WEB_SD_H

#include <stdint.h>
#include <string.h>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "SPI.h"

struct SdNode {
  std::string name;
  bool directory = true;
  std::string contents;
  std::map<std::string, std::shared_ptr<SdNode>> children;  // Sorted by name
};

class File {
public:
  File() = default;
  explicit File(std::shared_ptr<SdNode> node) : node(node) {
    if (node) nextChild = node->children.begin();
  }

  explicit operator bool() const { return node != nullptr; }
  bool isDirectory() const { return node && node->directory; }
  const char* name() const { return node ? node->name.c_str() : ""; }
  size_t size() const { return node ? node->contents.size() : 0; }

  File openNextFile() {
    if (!node || nextChild == node->children.end()) return File();
    return File((nextChild++)->second);
  }
  // The board's version returns the full path as a String. Both have length() and c_str()
  std::string getNextFileName(bool* isDirectory) {
    File next = openNextFile();
    *isDirectory = next.isDirectory();
    return next.name();
  }
  void rewindDirectory() {
    if (node) nextChild = node->children.begin();
  }
  size_t read(uint8_t* out, size_t maxLen) {
    if (!node || position >= node->contents.size()) return 0;
    size_t count = node->contents.size() - position;
    if (count > maxLen) count = maxLen;
    memcpy(out, node->contents.data() + position, count);
    position += count;
    return count;
  }
  void close() { node.reset(); }

private:
  std::shared_ptr<SdNode> node;
  std::map<std::string, std::shared_ptr<SdNode>>::iterator nextChild;
  size_t position = 0;
};

class SDClass {
public:
  bool begin(uint8_t, SPIClass&, uint32_t) { return true; }
  void end() {}
  bool exists(const char* path) { return find(path) != nullptr; }
  File open(const char* path) { return File(find(path)); }

  // Adds a file and every folder above it
  void addFile(const char* path, const char* contents) {
    std::shared_ptr<SdNode> node = root;
    for (const std::string& part : split(path)) {
      std::shared_ptr<SdNode>& child = node->children[part];
      if (!child) {
        child = std::make_shared<SdNode>();
        child->name = part;
      }
      node = child;
    }
    node->directory = false;
    node->contents = contents;
  }

private:
  std::shared_ptr<SdNode> root = std::make_shared<SdNode>();

  static std::vector<std::string> split(const char* path) {
    std::vector<std::string> parts;
    std::string part;
    for (const char* c = path;; c++) {
      if (*c == '/' || *c == '\0') {
        if (!part.empty()) parts.push_back(part);
        part.clear();
        if (*c == '\0') return parts;
      } else {
        part += *c;
      }
    }
  }

  std::shared_ptr<SdNode> find(const char* path) {
    std::shared_ptr<SdNode> node = root;
    for (const std::string& part : split(path)) {
      auto found = node->children.find(part);
      if (found == node->children.end()) return nullptr;
      node = found->second;
    }
    return node;
  }
};
extern SDClass SD;

#endif
