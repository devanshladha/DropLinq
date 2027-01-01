#include "protocol/protocol.hpp"

#include <nlohmann/json.hpp>

namespace lanshare {
namespace {

using nlohmann::json;

constexpr const char* kNames[] = {"HELLO", "OFFER", "ACCEPT", "DECLINE", "CANCEL", "ERROR", "DONE"};
constexpr std::size_t kMaxText = 255;
constexpr std::size_t kMaxFiles = 1000;

bool readString(const json& j, const char* key, std::string& out) {
  const auto it = j.find(key);
  if (it == j.end() || !it->is_string()) return false;
  out = it->get<std::string>();
  return !out.empty() && out.size() <= kMaxText;
}

bool readNumber(const json& j, const char* key, std::uint64_t& out) {
  const auto it = j.find(key);
  if (it == j.end() || !it->is_number_unsigned()) return false;
  out = it->get<std::uint64_t>();
  return true;
}

// A file name must never be able to leave the download folder.
bool safeName(const std::string& name) {
  return name != "." && name != ".." &&
         name.find_first_of(std::string_view("/\\\0", 3)) == std::string::npos;
}

bool readFiles(const json& j, std::vector<FileInfo>& out) {
  const auto it = j.find("files");
  if (it == j.end() || !it->is_array() || it->empty() || it->size() > kMaxFiles) return false;
  for (const auto& item : *it) {
    FileInfo file;
    if (!item.is_object() || !readString(item, "name", file.name) || !safeName(file.name) ||
        !readNumber(item, "size", file.size)) {
      return false;
    }
    out.push_back(std::move(file));
  }
  return true;
}

}  // namespace

std::string encodeFrame(const Message& m) {
  json j{{"type", kNames[static_cast<int>(m.type)]}};
  switch (m.type) {
    case Type::Hello:
      j["version"] = m.version;
      j["deviceId"] = m.deviceId;
      j["name"] = m.name;
      break;
    case Type::Offer:
      j["transferId"] = m.transferId;
      j["files"] = json::array();
      for (const auto& f : m.files) j["files"].push_back({{"name", f.name}, {"size", f.size}});
      break;
    case Type::Accept:
    case Type::Cancel:
    case Type::Done:
      j["transferId"] = m.transferId;
      break;
    case Type::Decline:
      j["transferId"] = m.transferId;
      j["reason"] = m.reason;
      break;
    case Type::Error:
      j["code"] = m.code;
      j["text"] = m.text;
      break;
  }
  const std::string body = j.dump(-1, ' ', false, json::error_handler_t::replace);
  if (body.size() > kMaxFrame) return {};
  const auto length = static_cast<std::uint32_t>(body.size());
  std::string frame;
  for (int shift = 24; shift >= 0; shift -= 8) {
    frame.push_back(static_cast<char>((length >> shift) & 0xFF));
  }
  return frame + body;
}

std::optional<Message> parseMessage(std::string_view payload) {
  const json j = json::parse(payload.begin(), payload.end(), nullptr, false);
  std::string type;
  if (!j.is_object() || !readString(j, "type", type)) return std::nullopt;

  Message m;
  bool ok = false;
  if (type == "HELLO") {
    m.type = Type::Hello;
    ok = readNumber(j, "version", m.version) && readString(j, "deviceId", m.deviceId) &&
         readString(j, "name", m.name);
  } else if (type == "OFFER") {
    m.type = Type::Offer;
    ok = readString(j, "transferId", m.transferId) && readFiles(j, m.files);
  } else if (type == "ACCEPT") {
    m.type = Type::Accept;
    ok = readString(j, "transferId", m.transferId);
  } else if (type == "DECLINE") {
    m.type = Type::Decline;
    ok = readString(j, "transferId", m.transferId) && readString(j, "reason", m.reason);
  } else if (type == "CANCEL") {
    m.type = Type::Cancel;
    ok = readString(j, "transferId", m.transferId);
  } else if (type == "DONE") {
    m.type = Type::Done;
    ok = readString(j, "transferId", m.transferId);
  } else if (type == "ERROR") {
    m.type = Type::Error;
    ok = readString(j, "code", m.code) && readString(j, "text", m.text);
  }
  if (!ok) return std::nullopt;
  return m;
}

void FrameDecoder::feed(const char* data, std::size_t size) {
  if (!failed_) buffer_.append(data, size);
}

std::optional<std::string> FrameDecoder::next() {
  if (failed_ || buffer_.size() < 4) return std::nullopt;
  std::uint32_t length = 0;
  for (int i = 0; i < 4; ++i) {
    length = (length << 8) | static_cast<unsigned char>(buffer_[i]);
  }
  if (length == 0 || length > kMaxFrame) {
    failed_ = true;
    return std::nullopt;
  }
  if (buffer_.size() - 4 < length) return std::nullopt;
  std::string payload = buffer_.substr(4, length);
  buffer_.erase(0, 4 + static_cast<std::size_t>(length));
  return payload;
}

bool Session::apply(const Message& m, Side from) {
  if (state_ == State::Closed) return false;
  if (m.type == Type::Error) {
    state_ = State::Closed;
    return true;
  }
  // An answer or cancel that crossed our CANCEL on the network is harmless.
  if (state_ == State::Ready && !cancelledId_.empty() && m.transferId == cancelledId_ &&
      (m.type == Type::Accept || m.type == Type::Decline || m.type == Type::Cancel)) {
    return true;
  }
  const bool sameTransfer = m.transferId == transferId_;
  switch (state_) {
    case State::AwaitHostHello:
      if (m.type != Type::Hello || from != Side::Host || m.version != kVersion) return false;
      state_ = State::AwaitClientHello;
      return true;
    case State::AwaitClientHello:
      if (m.type != Type::Hello || from != Side::Client || m.version != kVersion) return false;
      state_ = State::Ready;
      return true;
    case State::Ready:
      if (m.type != Type::Offer || from != Side::Host) return false;
      transferId_ = m.transferId;
      state_ = State::Offered;
      return true;
    case State::Offered:
      if (m.type == Type::Accept && from == Side::Client && sameTransfer) {
        state_ = State::Accepted;
        return true;
      }
      if (m.type == Type::Decline && from == Side::Client && sameTransfer) {
        state_ = State::Ready;
        return true;
      }
      [[fallthrough]];
    case State::Accepted:
      if (state_ == State::Accepted && m.type == Type::Done && from == Side::Client &&
          sameTransfer) {
        state_ = State::Ready;
        return true;
      }
      if (m.type != Type::Cancel || !sameTransfer) return false;
      cancelledId_ = transferId_;
      state_ = State::Ready;
      return true;
    case State::Closed:
      break;
  }
  return false;
}

}  // namespace lanshare