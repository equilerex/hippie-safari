#ifndef CARD_SCANNER_H
#define CARD_SCANNER_H

#include <SD.h>
#include <functional>
#include <string>
#include <vector>

// Walks the audio folders and describes them as the lines of ClipList. Works in small steps,
// so the box can check the card while people use it.
class CardScanner {
public:
  using LineSink = std::function<void(const std::string&)>;

  // Opens one folder or reads a few names. False when everything is read.
  bool step(const LineSink& out);
  uint8_t percent() const;

private:
  enum class Stage { TYPES, EGGS, FOLDER, MODE, DONE };
  struct Folder {
    char kind;  // T or E
    std::string name;
  };

  Stage stage = Stage::TYPES;
  File dir;
  bool listing = false;
  std::vector<std::string> clips, folders;  // In the folder that is being listed

  std::vector<Folder> contentFolders;
  size_t current = 0;
  std::vector<std::string> modes;  // Mode folders of the current one
  size_t mode = 0;

  std::string contentPath() const;
  std::string pathToList() const;
  void onListed(const LineSink& out);
  void nextMode();
  void sendModeConfig(const LineSink& out) const;
};

#endif  // CARD_SCANNER_H
