#ifndef POSITIONSTORE_H
#define POSITIONSTORE_H

#include <string>

// Where every button and easter egg is in its clips, kept when the power goes
class PositionStore {
public:
  virtual ~PositionStore() = default;
  // Empty when nothing was saved. Keys have at most 15 characters.
  virtual std::string load(const std::string& key) = 0;
  virtual void save(const std::string& key, const std::string& value) = 0;
};

#endif  // POSITIONSTORE_H
