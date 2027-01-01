#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "protocol/protocol.hpp"

namespace lanshare {

struct Offer {
  std::string transferId;
  std::string from;
  std::vector<FileInfo> files;
};

struct Answer {
  std::string transferId;
  std::string result;  // accepted, declined, cancelled, timed out, failed: ...
};

// All networking runs on one internal thread. Callbacks arrive on that
// thread, so return quickly from them.
class Engine {
 public:
  Engine(std::string deviceName, std::function<void(const Offer&)> onOffer,
         std::function<void(const Answer&)> onAnswer);
  ~Engine();  // never destroy the engine from inside a callback

  std::uint16_t listen(std::uint16_t port = 0);  // returns the real port
  // With a path, the file is sent after ACCEPT. Without one, offer only.
  std::string sendOffer(const std::string& ip, std::uint16_t port, FileInfo file,
                        std::string path = {});
  void setDownloadDir(std::string dir);  // needed to receive file bytes
  void respond(const std::string& transferId, bool accept);
  void stop();  // closes everything; listen() can be called again

  struct Impl;  // internal, defined in engine.cpp

 private:
  std::unique_ptr<Impl> impl_;
};

}  // namespace lanshare