#ifndef CONTENTMANAGERIMPL_H
#define CONTENTMANAGERIMPL_H


#include <vector>
#include <SD.h>
#include "../include/ContentManager.h"

class ContentManagerImpl : public ContentManager {
private:
  std::vector<TypeContent> cachedTypes;
  ContentState state;
  char lastError[256] = {0};

  std::map<EasterEggPattern, TypeContent> cachedEasterEggs;

  // Helper: scan single type folder for mode folders
  bool scanTypeFolder(uint8_t typeIndex, File& typeFolder, TypeContent& outContent);

  // Helper: add the clips and time windows of every mode folder. True if there were clips.
  bool scanModeFolders(File& parent, const std::string& parentPath, TypeContent& outContent);

  // Helper: collect .wav files from folder
  bool collectVariants(File& folder, std::vector<std::string>& outVariants);

  // Helper: load config from a mode folder
  bool loadModeFolderConfig(const std::string& parentPath, const char* modeFolderName, ModeConfig& outConfig);

  // Helper: deprecated - kept for reference only
  bool loadModeConfig(uint8_t typeIndex, const char* folderPath, TypeContent& outContent);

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
  bool discoverEasterEggs() override;
  const TypeContent* getEasterEgg(EasterEggPattern pattern) const override;
  const char* getEasterEggVariantPath(EasterEggPattern pattern, uint8_t variantIndex) const override;
  const char* getLastError() const override;
};


#endif // CONTENTMANAGERIMPL_H
