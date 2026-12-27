#ifndef WEBSERVERMANAGERIMPL_H
#define WEBSERVERMANAGERIMPL_H

#include <functional>
#include <string>
#include <DNSServer.h>
#include <WebServer.h>
#include "../include/WebServerManager.h"
#include "FileRoutes.h"

class WebServerManagerImpl : public WebServerManager {
private:
  BoxWebServer server{80};
  FileRoutes fileRoutes{server};
  DNSServer nameServer;
  char lastError[128] = {0};
  std::function<std::string()> healthProvider;
  std::function<void()> pageListener;
  std::function<void()> keepPlaying;
  std::function<time_t()> readClock;
  std::function<bool(time_t)> writeClock;
  std::function<bool(time_t)> wantsPhoneTime;

  void handleRoot();
  void handleLogList();
  void handleFile();
  void handleNotFound();
  bool sendToWelcomePage();
  void sendClock();
  void handleClockChange();

  // Streams a file from SD at PATH_LOGS_ROOT/<name> with the right content-type.
  void serveLogsFile(const char* name);
  void serveCardFile(const String& path);

public:
  WebServerManagerImpl() = default;
  ~WebServerManagerImpl() override = default;

  // Set before initialize(). health: body of GET /health. page: the dashboard was opened.
  void setHealthProvider(std::function<std::string()> provider) { healthProvider = provider; }
  // Called between the pieces of a file, so sound and buttons go on while a page loads
  void setKeepPlaying(std::function<void()> tick) { keepPlaying = tick; }
  // GET answers {"percent":n}, POST ?percent=n sets value and calls changed
  void addPercentSetting(const char* path, uint8_t lowest, uint8_t highest, uint8_t& value, std::function<void()> changed);
  // Local wall time written as if it were UTC, like everywhere on the box. write says if it took.
  void setClockHandlers(std::function<time_t()> read, std::function<bool(time_t)> write) {
    readClock = read;
    writeClock = write;
  }
  // Pages send the time of the phone with ?auto=1 when they open. wanted says if it is better than ours.
  void setPhoneTimeJudge(std::function<bool(time_t)> wanted) { wantsPhoneTime = wanted; }
  void setPageListener(std::function<void()> listener) { pageListener = listener; }

  // The files page. Its connections to the box are set before initialize().
  FileRoutes& files() { return fileRoutes; }

  bool initialize() override;
  void update() override;
  const char* getLastError() const override;
};

#endif // WEBSERVERMANAGERIMPL_H
