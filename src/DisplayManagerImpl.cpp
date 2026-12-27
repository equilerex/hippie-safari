#include <Arduino.h>
#include <cstring>
#include <driver/gpio.h>
#include <soc/gpio_struct.h>
#include "DisplayManagerImpl.h"

constexpr uint8_t PIN_OLED_SDA = 5;
constexpr uint8_t PIN_OLED_SCL = 22;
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

bool DisplayManagerImpl::initialize(TwoWire*) {
  if (available) return true;
  display = new U8G2_SH1106_128X64_NONAME_F_SW_I2C(U8G2_R0, PIN_OLED_SCL, PIN_OLED_SDA, U8X8_PIN_NONE);
  display->getU8x8()->byte_cb = sendToDisplay;
  display->initDisplay();
  draw(Screen::starting(0), 0, true);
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

void DisplayManagerImpl::showStarting(uint8_t percent) { show(Screen::starting(percent)); }

void DisplayManagerImpl::showReady(uint8_t speedPercent, uint8_t volumePercent) { show(Screen::settings(speedPercent, volumePercent)); }

void DisplayManagerImpl::showSettings(uint8_t speedPercent, uint8_t volumePercent) {
  Screen screen = Screen::settings(speedPercent, volumePercent);
  screen.standbyAfterMs = 0;
  show(screen);
}

void DisplayManagerImpl::showNowPlaying(const char* filename) { show(Screen::nowPlaying(filename)); }

void DisplayManagerImpl::showEasterEgg(const char* eggTitle, const char* filename, bool shrug) {
  show(Screen::easterEgg(eggTitle, filename, shrug));
}

void DisplayManagerImpl::showStandby() { show(Screen::waiting()); }

void DisplayManagerImpl::showDebug(const char* line1, const char* line2) { show(Screen::message(line1, line2)); }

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

void DisplayManagerImpl::showFlash(const char* time) { show(Screen::updating(time)); }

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
    Maintenance maintenance = wantedMaintenance;
    portEXIT_CRITICAL(&noteLock);
    if (painter.setMaintenance(maintenance) && screen.standby) isNew = true;
    if (splashes) painter.setSplashes(std::move(splashes->waiting), std::move(splashes->maintenance));
    delete splashes;
    if (!isNew && screen.standbyAfterMs && millis() - shownSinceMs >= screen.standbyAfterMs) {
      screen = Screen::waiting();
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
    shownSplashes = painter.splashPosition();
    if (missedAnswers != repairedMisses && (!waitMs || waitMs > 1100)) waitMs = 1100;  // Come back for the repair
    frameUs = max<uint32_t>(frameUs, micros() - startUs);
    xSemaphoreGive(pins);
  }
}

uint32_t DisplayManagerImpl::draw(const Screen& screen, uint32_t shownMs, bool isNew, bool sendAll) {
  ScreenPainter::Frame frame = painter.draw(display->getU8g2(), screen, shownMs, millis(), isNew);
  // A line that stands still is not sent again. Rows are 8 pixels high, and letters of both lines
  // reach into rows 3 and 4, so these go with either.
  if (frame.all || sendAll || (frame.topMoves && frame.bottomMoves)) display->sendBuffer();
  else if (frame.topMoves) display->updateDisplayArea(0, 0, 16, 5);
  else display->updateDisplayArea(0, 3, 16, 5);
  return frame.waitMs;
}
