#ifndef WEBSERVERMANAGERIMPL_H
#define WEBSERVERMANAGERIMPL_H

#include <functional>
#include <string>
#include <WebServer.h>
#include "../include/WebServerManager.h"

class WebServerManagerImpl : public WebServerManager {
private:
  WebServer server{80};
  char lastError[128] = {0};
  std::function<std::string()> healthProvider;
  std::function<void()> pageListener;

  void handleRoot();
  void handleLogList();
  void handleFile();
  void handleNotFound();

  // Streams a file from SD at PATH_LOGS_ROOT/<name> with the right content-type.
  void serveLogsFile(const char* name);

public:
  WebServerManagerImpl() = default;
  ~WebServerManagerImpl() override = default;

  // Set before initialize(). health: body of GET /health. page: the dashboard was opened.
  void setHealthProvider(std::function<std::string()> provider) { healthProvider = provider; }
  void setPageListener(std::function<void()> listener) { pageListener = listener; }

  bool initialize() override;
  void update() override;
  const char* getLastError() const override;
};

#endif // WEBSERVERMANAGERIMPL_H
