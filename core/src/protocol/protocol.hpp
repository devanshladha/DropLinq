#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lanshare {

inline constexpr std::uint32_t kMaxFrame = 1u << 20;  // 1 MiB
inline constexpr std::uint64_t kVersion = 1;

enum class Type { Hello, Offer, Accept, Decline, Cancel, Error, Done };

struct FileInfo {
  std::string name;
  std::uint64_t size = 0;
};

struct Message {
  Type type = Type::Error;
  std::uint64_t version = 0;    // Hello
  std::string deviceId;         // Hello
  std::string name;             // Hello
  std::string transferId;       // Offer, Accept, Decline, Cancel
  std::vector<FileInfo> files;  // Offer
  std::string reason;           // Decline
  std::string code;             // Error
  std::string text;             // Error
};

// Returns an empty string if the message is too large to send.
std::string encodeFrame(const Message& message);
std::optional<Message> parseMessage(std::string_view payload);

// Turns a TCP byte stream back into messages. Call next() until it
// returns nothing after every feed().
class FrameDecoder {
 public:
  void feed(const char* data, std::size_t size);
  std::optional<std::string> next();
  bool failed() const { return failed_; }  // if true, close the connection

 private:
  std::string buffer_;
  bool failed_ = false;
};

enum class Side { Host, Client };
enum class State { AwaitHostHello, AwaitClientHello, Ready, Offered, Accepted, Closed };

// Both devices run one of these, feeding it every message sent or received.
class Session {
 public:
  // `from` is who sent the message. False means it is not allowed: close.
  bool apply(const Message& message, Side from);
  State state() const { return state_; }

 private:
  State state_ = State::AwaitHostHello;
  std::string transferId_;
  std::string cancelledId_;
};

}  // namespace lanshare