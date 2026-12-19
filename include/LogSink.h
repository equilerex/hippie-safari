#ifndef LOGSINK_H
#define LOGSINK_H

#include <cstddef>

// The write seam of the logger. SdLogSink is the real one, the native tests use
// an in-memory one.
class ILogSink {
public:
  virtual ~ILogSink() = default;

  virtual bool exists(const char* path) = 0;
  virtual bool makeDir(const char* path) = 0;
  // Overwrite a whole file
  virtual bool writeFile(const char* path, const char* content) = 0;
  // Read up to maxLen-1 bytes, null terminated
  virtual bool readFile(const char* path, char* out, size_t maxLen) = 0;
  // Batch append: open once, append lines, close
  virtual bool openAppend(const char* path) = 0;
  virtual bool append(const char* line) = 0;
  virtual void close() = 0;
  // Restart the storage after writes kept failing (card pulled and put back)
  virtual bool remount() { return true; }
};

#endif // LOGSINK_H
