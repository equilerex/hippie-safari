#include "DisplayManagerImpl.h"
#include <Arduino.h>
#include <string.h>

void DisplayManagerImpl::truncateFilename(char *dest, size_t maxlen, const char *src)
{
  if (!src)
  {
    dest[0] = '\0';
    return;
  }

  // Extract basename (after last /)
  const char *basename = strrchr(src, '/');
  if (basename)
  {
    basename++; // Skip the /
  }
  else
  {
    basename = src;
  }

  // Strip extension (.wav, .mp3, etc.)
  size_t len = strlen(basename);
  const char *ext = strrchr(basename, '.');
  if (ext)
  {
    len = ext - basename;
  }

  // Truncate to maxlen
  if (len > maxlen - 1)
  {
    len = maxlen - 1;
  }

  strncpy(dest, basename, len);
  dest[len] = '\0';
}

bool DisplayManagerImpl::initialize(TwoWire *bus)
{
  this->bus = bus;

  // Its own bus: GPIO 5 (SDA) and GPIO 22 (SCL). Slow, a full screen takes about 0.4 s
  if (!display) display = new U8G2_SH1106_128X64_NONAME_F_SW_I2C(U8G2_R0, 22, 5, U8X8_PIN_NONE);
  display->initDisplay();
  available = true;
  showStarting(0);
  display->setPowerSave(0);  // On, after the noise in its memory is overwritten
  return true;
}

void DisplayManagerImpl::showStarting(uint8_t percent)
{
  if (!available || !display)
    return;

  if (!startingShown)
  {
    display->clearBuffer();
    display->setFont(u8g2_font_mystery_quest_24_tf);
    display->drawStr((128 - display->getStrWidth("Hippy Safari")) / 2, 32, "Hippy Safari");
  }
  // Rows 6 and 7 of 8, so later calls can send only these
  display->drawFrame(14, 50, 100, 10);
  display->drawBox(14, 50, percent > 100 ? 100 : percent, 10);
  if (startingShown)
    display->updateDisplayArea(0, 6, 16, 2);
  else
    display->sendBuffer();
  startingShown = true;
}

void DisplayManagerImpl::restorePins()
{
  if (!available || !display)
    return;
  display->initDisplay();
  display->setPowerSave(0);
}

bool DisplayManagerImpl::isAvailable() const
{
  return available;
}

void DisplayManagerImpl::showNowPlaying(const char *filename, size_t bytesRead, size_t totalBytes, bool isEasterEgg)
{
  if (!available || !display)
    return;

  // Mystery Quest 24 characters are wide; truncate to 12 chars to ensure it fits on screen
  char basename[13];
  truncateFilename(basename, sizeof(basename), filename);

  display->clearBuffer();
  display->setFont(u8g2_font_mystery_quest_24_tf);

  // Draw header
  display->drawStr(0, 24, isEasterEgg ? "Naughty <3:" : "Playing:");

  // Draw track name
  display->drawStr(0, 52, basename);

  display->sendBuffer();
}

void DisplayManagerImpl::showStandby()
{
  if (!available || !display)
    return;

  display->clearBuffer();
  display->setFont(u8g2_font_mystery_quest_24_tf);
  int w = display->getStrWidth("Hippy Safari");
  display->drawStr((128 - w) / 2, 32, "Hippy Safari");
  display->sendBuffer();
}

void DisplayManagerImpl::showDebug(const char *line1, const char *line2)
{
  if (!available || !display)
    return;

  display->clearBuffer();
  display->setFont(u8g2_font_mystery_quest_24_tf);
  if (line1)
  {
    int w = display->getStrWidth(line1);
    display->drawStr((128 - w) / 2, 28, line1);
  }
  if (line2)
  {
    int w = display->getStrWidth(line2);
    display->drawStr((128 - w) / 2, 56, line2);
  }
  display->sendBuffer();
}

void DisplayManagerImpl::clear()
{
  if (!available || !display)
    return;
  display->clearBuffer();
  display->sendBuffer();
}

const char *DisplayManagerImpl::getLastError() const
{
  return lastError;
}
