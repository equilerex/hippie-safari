#include <Arduino.h>
#include <cstring>
#include <driver/gpio.h>
#include <soc/gpio_struct.h>
#include "DisplayManagerImpl.h"
#include "Marquee.h"
#include "PlayDoodle.h"
#include "ShrugDoodle.h"

constexpr uint8_t PIN_OLED_SDA = 5;
constexpr uint8_t PIN_OLED_SCL = 22;
constexpr uint32_t FRAME_MS = 30;            // Rest between two frames
constexpr uint32_t SETTINGS_SHOWN_MS = 4000;
constexpr BaseType_t DRAWING_CORE = 0;     // loop() with the sound runs on core 1
constexpr UBaseType_t DRAWING_PRIORITY = 1;  // Wi-Fi is on the same core and goes first

// ---- Bits to the display. U8g2 sets up a pin again for every bit, which took 0.4 s for a screen.
// These pins stay open drain and are only switched.

static uint32_t missedAnswers = 0;  // The display confirms every byte

static inline void setPin(uint8_t pin, bool high) {
  if (high) GPIO.out_w1ts = 1UL << pin;
  else GPIO.out_w1tc = 1UL << pin;
}
static inline void halfBit() { ets_delay_us(1); }

static void sendByte(uint8_t value) {
  for (int bit = 7; bit >= 0; bit--) {
    setPin(PIN_OLED_SDA, value >> bit & 1);
    halfBit();
    setPin(PIN_OLED_SCL, true);
    halfBit();
    setPin(PIN_OLED_SCL, false);
  }
  setPin(PIN_OLED_SDA, true);
  halfBit();
  setPin(PIN_OLED_SCL, true);
  halfBit();
  if (GPIO.in >> PIN_OLED_SDA & 1) missedAnswers++;
  setPin(PIN_OLED_SCL, false);
}

static uint8_t sendToDisplay(u8x8_t* u8x8, uint8_t message, uint8_t count, void* data) {
  switch (message) {
    case U8X8_MSG_BYTE_INIT:
      for (uint8_t pin : {PIN_OLED_SDA, PIN_OLED_SCL}) {
        gpio_config_t config = {};
        config.pin_bit_mask = 1ULL << pin;
        config.mode = GPIO_MODE_INPUT_OUTPUT_OD;
        config.pull_up_en = GPIO_PULLUP_ENABLE;
        setPin(pin, true);
        gpio_config(&config);
      }
      break;
    case U8X8_MSG_BYTE_START_TRANSFER:
      setPin(PIN_OLED_SDA, false);
      halfBit();
      setPin(PIN_OLED_SCL, false);
      sendByte(u8x8_GetI2CAddress(u8x8));
      break;
    case U8X8_MSG_BYTE_SEND:
      for (uint8_t i = 0; i < count; i++) sendByte(static_cast<uint8_t*>(data)[i]);
      break;
    case U8X8_MSG_BYTE_END_TRANSFER:
      setPin(PIN_OLED_SDA, false);
      halfBit();
      setPin(PIN_OLED_SCL, true);
      halfBit();
      setPin(PIN_OLED_SDA, true);
      ets_delay_us(3);  // The bus wants 1.3 us of rest. With 1 the display missed the start of some packets
      break;
  }
  return 1;
}

// ---- Called from loop(): leave a note

void DisplayManagerImpl::setLine(Screen& screen, uint8_t index, const char* text, uint8_t y, bool centered) {
  Line& line = screen.lines[index];
  snprintf(line.text, sizeof(line.text), "%s", text ? text : "");
  line.y = y;
  line.centered = centered;
}

bool DisplayManagerImpl::initialize(TwoWire*) {
  if (available) return true;
  display = new U8G2_SH1106_128X64_NONAME_F_SW_I2C(U8G2_R0, PIN_OLED_SCL, PIN_OLED_SDA, U8X8_PIN_NONE);
  display->getU8x8()->byte_cb = sendToDisplay;
  display->initDisplay();
  Screen start;
  setLine(start, 0, "Hippy Safari", 32, true);
  start.startPercent = 0;
  draw(start, 0, true);
  display->setPowerSave(0);  // On, after the noise in its memory is overwritten

  pins = xSemaphoreCreateMutex();
  available = pins && xTaskCreatePinnedToCore([](void* self) { static_cast<DisplayManagerImpl*>(self)->drawForever(); }, "display",
                                              4096, this, DRAWING_PRIORITY, &drawingTask, DRAWING_CORE) == pdPASS;
  return available;
}

void DisplayManagerImpl::show(const Screen& screen) {
  if (!available) return;
  portENTER_CRITICAL(&noteLock);
  wanted = screen;
  wantedNumber++;
  portEXIT_CRITICAL(&noteLock);
  xTaskNotifyGive(drawingTask);
}

void DisplayManagerImpl::showStarting(uint8_t percent) {
  Screen screen;
  setLine(screen, 0, "Hippy Safari", 32, true);
  screen.startPercent = min<uint8_t>(percent, 100);
  show(screen);
}

DisplayManagerImpl::Screen DisplayManagerImpl::settingsScreen(uint8_t speedPercent, uint8_t volumePercent) {
  char speed[20], volume[20];
  if (speedPercent % 10) snprintf(speed, sizeof(speed), "Speed %u.%02ux", speedPercent / 100, speedPercent % 100);
  else if (speedPercent % 100) snprintf(speed, sizeof(speed), "Speed %u.%ux", speedPercent / 100, speedPercent % 100 / 10);
  else snprintf(speed, sizeof(speed), "Speed %ux", speedPercent / 100);
  snprintf(volume, sizeof(volume), "Volume %u%%", volumePercent);
  Screen screen;
  setLine(screen, 0, speed, 24, true);
  setLine(screen, 1, volume, 52, true);
  return screen;
}

void DisplayManagerImpl::showReady(uint8_t speedPercent, uint8_t volumePercent) {
  Screen screen = settingsScreen(speedPercent, volumePercent);
  screen.standbyAfterMs = SETTINGS_SHOWN_MS;
  show(screen);
}

void DisplayManagerImpl::showSettings(uint8_t speedPercent, uint8_t volumePercent) {
  show(settingsScreen(speedPercent, volumePercent));
}

DisplayManagerImpl::Screen DisplayManagerImpl::playingScreen(const char* title, const char* filename) {
  if (!filename) filename = "";
  const char* slash = strrchr(filename, '/');
  char name[sizeof(Line::text)];
  snprintf(name, sizeof(name), "%s", slash ? slash + 1 : filename);
  if (char* ending = strrchr(name, '.')) *ending = '\0';
  Screen screen;
  setLine(screen, 0, title, 24, false);
  setLine(screen, 1, name, 52, false);
  return screen;
}

void DisplayManagerImpl::showNowPlaying(const char* filename) {
  Screen screen = playingScreen("", filename);
  screen.playing = true;
  show(screen);
}

void DisplayManagerImpl::showEasterEgg(const char* eggTitle, const char* filename, bool shrug) {
  char title[sizeof(Line::text)];
  snprintf(title, sizeof(title), "Naughty <3: Easter egg: %s", eggTitle);
  Screen screen = playingScreen(title, filename);
  if (shrug) screen.doodleMs = ShrugDoodle::SHOWN_MS;
  show(screen);
}

DisplayManagerImpl::Screen DisplayManagerImpl::standbyScreen() {
  Screen screen;
  screen.standby = true;
  return screen;
}

void DisplayManagerImpl::showStandby() { show(standbyScreen()); }

void DisplayManagerImpl::showDebug(const char* line1, const char* line2) {
  Screen screen;
  setLine(screen, 0, line1, 28, true);
  setLine(screen, 1, line2, 56, true);
  show(screen);
}

void DisplayManagerImpl::clear() { show(Screen()); }

void DisplayManagerImpl::releasePins() {
  if (available) xSemaphoreTake(pins, portMAX_DELAY);  // At most one screen, about 30 ms
}

void DisplayManagerImpl::restorePins() {
  if (!available) return;
  display->initDisplay();
  display->setPowerSave(0);
  portENTER_CRITICAL(&noteLock);
  wantedNumber++;  // Draw everything again
  portEXIT_CRITICAL(&noteLock);
  xSemaphoreGive(pins);
  xTaskNotifyGive(drawingTask);
}

uint32_t DisplayManagerImpl::missedAnswerCount() const { return missedAnswers; }

// ---- The task

void DisplayManagerImpl::setSplashes(SplashList&& waiting, SplashList&& maintenance) {
  if (!available) return;
  Splashes* arriving = new Splashes{std::move(waiting), std::move(maintenance)};
  portENTER_CRITICAL(&noteLock);
  std::swap(arriving, arrivedSplashes);
  portEXIT_CRITICAL(&noteLock);
  delete arriving;  // One the task never took
}

void DisplayManagerImpl::setMaintenance(const Maintenance& now) {
  if (!available) return;
  portENTER_CRITICAL(&noteLock);
  wantedMaintenance = now;
  portEXIT_CRITICAL(&noteLock);
  xTaskNotifyGive(drawingTask);
}

void DisplayManagerImpl::showFlash(const char* time) {
  Screen screen;
  snprintf(screen.smallLine, sizeof(screen.smallLine), "since %s, 2 min", time);
  setLine(screen, 0, "Updating", 32, true);
  show(screen);
}

void DisplayManagerImpl::drawForever() {
  Screen screen;
  uint32_t number = 0, shownSinceMs = 0, waitMs = 0, repairedMisses = missedAnswers, repairedMs = 0;
  while (true) {
    ulTaskNotifyTake(pdTRUE, waitMs ? pdMS_TO_TICKS(waitMs) : portMAX_DELAY);

    portENTER_CRITICAL(&noteLock);
    bool isNew = wantedNumber != number;
    if (isNew) screen = wanted;
    number = wantedNumber;
    Splashes* splashes = arrivedSplashes;
    arrivedSplashes = nullptr;
    bool maintenanceChanged = wantedMaintenance.copying != maintenance.copying;
    maintenance = wantedMaintenance;
    portEXIT_CRITICAL(&noteLock);
    if (maintenanceChanged && screen.standby) isNew = true;
    if (splashes) {
      standbyShow.setSplashes(std::move(splashes->waiting));
      maintenanceShow.setSplashes(std::move(splashes->maintenance));
    }
    delete splashes;
    if (!isNew && screen.standbyAfterMs && millis() - shownSinceMs >= screen.standbyAfterMs) {
      screen = standbyScreen();
      isNew = true;
    }
    if (isNew) shownSinceMs = millis();

    xSemaphoreTake(pins, portMAX_DELAY);
    // A disturbed command can switch the display off or shift the picture. Set it up again.
    bool repair = missedAnswers != repairedMisses && millis() - repairedMs > 1000;
    if (repair) {
      display->initDisplay();
      display->setPowerSave(0);
      repairedMisses = missedAnswers;
      repairedMs = millis();
    }
    uint32_t startUs = micros();
    waitMs = draw(screen, millis() - shownSinceMs, isNew, repair);
    shownSplashes = standbyShow.splashPosition();
    if (missedAnswers != repairedMisses && (!waitMs || waitMs > 1100)) waitMs = 1100;  // Come back for the repair
    frameUs = max<uint32_t>(frameUs, micros() - startUs);
    xSemaphoreGive(pins);
  }
}

uint32_t DisplayManagerImpl::draw(const Screen& screen, uint32_t shownMs, bool isNew, bool sendAll) {
  display->clearBuffer();
  if (shownMs < screen.doodleMs) {
    ShrugDoodle::draw(display->getU8g2(), shownMs);
    display->sendBuffer();
    doodleShows = true;
    return FRAME_MS;
  }
  if (doodleShows) isNew = true;  // All of the doodle has to go
  doodleShows = false;
  shownMs -= screen.doodleMs;
  display->setFont(u8g2_font_mystery_quest_24_tf);

  bool moves[2] = {false, false};
  for (uint8_t i = 0; i < 2; i++) {
    const Line& line = screen.lines[i];
    if (!line.text[0]) continue;
    int width = display->getUTF8Width(line.text);
    moves[i] = Marquee::scrolls(width);
    int x = line.centered && !moves[i] ? (Marquee::SCREEN_WIDTH - width) / 2 : Marquee::loopX(width, shownMs);
    display->drawUTF8(x, line.y, line.text);
    int nextX = x + width + Marquee::GAP;
    if (moves[i] && nextX < Marquee::SCREEN_WIDTH) display->drawUTF8(nextX, line.y, line.text);
  }
  if (screen.playing) {
    PlayDoodle::draw(display->getU8g2(), shownMs);
    moves[0] = true;
  }
  if (screen.startPercent >= 0) {
    display->drawFrame(14, 50, 100, 10);
    display->drawBox(14, 50, screen.startPercent, 10);
  }
  if (screen.smallLine[0]) MaintenanceShow::drawSmall(display->getU8g2(), screen.smallLine);
  uint32_t waitMs = 0;
  if (screen.standby) {
    bool atWork = maintenance.copying;
    if (isNew && atWork) maintenanceShow.start(millis());
    if (isNew && !atWork) standbyShow.start(millis());
    StandbyShow::Frame frame = atWork ? maintenanceShow.draw(display->getU8g2(), maintenance, millis())
                                      : standbyShow.draw(display->getU8g2(), millis());
    moves[0] = frame.topMoves;
    moves[1] = frame.bottomMoves;
    waitMs = frame.waitMs ? frame.waitMs : FRAME_MS;
  } else if (moves[0] || moves[1]) waitMs = FRAME_MS;
  else if (screen.standbyAfterMs) waitMs = screen.standbyAfterMs > shownMs ? screen.standbyAfterMs - shownMs : 1;

  // A line that stands still is not sent again. Rows are 8 pixels high, and letters of both lines
  // reach into rows 3 and 4, so these go with either.
  if (isNew || sendAll || (moves[0] && moves[1])) display->sendBuffer();
  else if (moves[0]) display->updateDisplayArea(0, 0, 16, 5);
  else display->updateDisplayArea(0, 3, 16, 5);
  return waitMs;
}
