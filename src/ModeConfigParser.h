#ifndef MODE_CONFIG_PARSER_H
#define MODE_CONFIG_PARSER_H

#include "../include/Config.h"

// A mode folder's config.json -> time windows. False when it does not parse or
// has no window; outConfig is only usable on true.
bool parseModeConfigJson(const char* json, const char* modeName, ModeConfig& outConfig);

// Which files in a content folder count as clips
bool isClipFileName(const char* fileName);

#endif // MODE_CONFIG_PARSER_H
