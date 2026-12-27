#ifndef CONTENTMANAGERIMPL_H
#define CONTENTMANAGERIMPL_H


#include <functional>
#include <memory>
#include <vector>
#include <SD.h>
#include "../include/ContentManager.h"
#include "CardScanner.h"
#include "ClipList.h"

class ContentManagerImpl : public ContentManager {
private:
  // Compares the card with the saved list the box started from
  struct CardCheck {
    CardScanner scanner;
    LineHash hash;
    uint32_t savedHash = 0;
    uint32_t lastHash = 0;
    bool scannedBefore = false;
  };

  ClipList content;
  ContentState state;
  char lastError[256] = {0};
  std::unique_ptr<CardCheck> cardCheck;  // Set while there is something to check
  std::function<void(uint8_t)> onProgress;

  bool loadSavedList();
  void scanCard();  // Also saves the list

public:
  ContentManagerImpl() = default;
  ~ContentManagerImpl() override = default;

  bool initialize() override;
  bool discoverContent() override;
  uint8_t getTypeCount() const override;
  const TypeContent* getType(uint8_t typeIndex) const override;
  const std::vector<TypeContent>& getAllTypes() const override;
  const char* getVariantPath(uint8_t typeIndex, uint8_t variantIndex) const override;
  uint8_t getVariantCount(uint8_t typeIndex) const override;
  bool typeHasContent(uint8_t typeIndex) const override;
  const ContentState& getContentState() const override;
  bool retrySDMount() override;
  const TypeContent* getEasterEgg(EasterEggPattern pattern) const override;
  const char* getEasterEggVariantPath(EasterEggPattern pattern, uint8_t variantIndex) const override;
  const char* getLastError() const override;

  // Percent of a full scan. A start from the saved list has none.
  void setProgressListener(std::function<void(uint8_t)> listener) { onProgress = listener; }
  // After a start from the saved list: call until needsCardCheck() is false, each call reads a
  // little. True once the card has other clips. The saved list is gone then, restart the box.
  bool needsCardCheck() const { return cardCheck != nullptr; }
  bool cardChanged();
  // The files page changes the card: stop checking it and let the next start scan it
  void forgetSavedList();
};


#endif // CONTENTMANAGERIMPL_H
