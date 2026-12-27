#ifndef FILE_ROUTES_H
#define FILE_ROUTES_H

#ifdef __EMSCRIPTEN__
#error "Changing files is for the box only. The web version must not contain it"
#endif

#include <ctime>
#include <functional>
#include <string>
#include <SD.h>
#include <WebServer.h>

// The files page of the box and the routes behind it (docs/box-files-api.md). Everything runs
// inside a web request. While nobody uses the page there is nothing to do.
// The library reads an upload in blocks of 1436 bytes and waits the whole timeout, 5 s, for a block
// that does not get full. So the wait is short while the last block of a body arrives.
class BoxWebServer : public WebServer {
public:
  using WebServer::WebServer;
  void waitForBody(size_t bytesLeft) { _currentClient.Stream::setTimeout(bytesLeft < HTTP_RAW_BUFLEN ? 150 : HTTP_MAX_POST_WAIT); }
};

class FileRoutes {
public:
  struct Box {
    std::function<bool()> cardReady;
    // While true, nothing else may restart or write the card (InteractionCoordinator::setCardBusy)
    std::function<void(bool)> setCardBusy;
    std::function<void()> keepPlaying;
    std::function<void()> stopClip;
    // Writes waiting events to the card. False when some are still waiting.
    std::function<bool()> flushLog;
    // The saved clip list is wrong from now on
    std::function<void()> forgetClipList;
    // The lines of the standby screen were changed. They need no restart.
    std::function<void()> splashesChanged;
    std::function<time_t()> readClock;
  };

  explicit FileRoutes(BoxWebServer& server) : server(server) {}
  void setBox(const Box& connections) { box = connections; }
  void begin();

  // The box has to restart before it plays what is on the card
  bool hasUnusedChanges() const { return changed; }
  bool restartRequested() const { return restart; }
  // The box is about to be flashed
  bool pauseRequested() const { return pause; }
  // False when the page was never used
  bool usedWithin(uint32_t ms) const { return used && millis() - lastRequestMs < ms; }
  bool copiedWithin(uint32_t ms) const { return copied && millis() - lastPieceMs < ms; }

private:
  using Handler = void (FileRoutes::*)();

  BoxWebServer& server;
  Box box;
  std::string session;  // Empty: nobody is logged in
  uint32_t lastRequestMs = 0;
  uint32_t lastWrongPasswordMs = 0;
  uint32_t lastPieceMs = 0;  // Of a file that is sent or fetched
  bool used = false, copied = false, wrongPassword = false;
  void pieceMoves();
  bool changed = false, restart = false, pause = false;

  File upload;
  int uploadStatus = 0;  // The answer to the piece that is being received
  const char* uploadError = "";
  size_t uploadEnd = 0;  // Size of the upload after this piece
  int lastWriteError = 0;  // errno of the end of the last piece

  void onCard(const char* uri, HTTPMethod method, Handler handler);
  bool isOwnAddress();
  bool isLoggedIn();
  void fail(int status, const char* message);
  void done();
  std::string pathArgument(const char* name);

  void sendPage();
  void login();
  void sendState();
  void sendSpace();
  void loseUpload(int error);
  void sendList();
  void sendInfo();
  void sendPiece();
  void receivePiece();
  void answerPiece();
  void commit();
  void move();
  void makeFolder();
  void moveToTrash();
  void purge();
  void requestRestart();
  void requestPause();

  bool prepareChange(const std::string& path);
  bool trash(const std::string& path);
  bool note(const char* action, const std::string& from, const std::string& to);
  const char* problemInUpload(const std::string& path, size_t size);
};

// Sends without blocking buttons and sound. False when the phone took nothing for 5 s.
bool sendToPhone(WiFiClient& client, const uint8_t* data, size_t length, const std::function<void()>& keepPlaying);

#endif  // FILE_ROUTES_H
