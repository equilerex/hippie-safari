#ifndef SDLOGSINK_H
#define SDLOGSINK_H

#include <SD.h>
#include "../include/LogSink.h"

class SdLogSink : public ILogSink {
public:
  bool exists(const char* path) override;
  bool makeDir(const char* path) override;
  bool writeFile(const char* path, const char* content) override;
  bool readFile(const char* path, char* out, size_t maxLen) override;
  bool openAppend(const char* path) override;
  bool append(const char* line) override;
  void close() override;
  bool remount() override;

private:
  File appendFile;
};

#endif // SDLOGSINK_H
