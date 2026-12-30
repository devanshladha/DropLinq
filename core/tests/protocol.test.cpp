#include <gtest/gtest.h>

#include "protocol/protocol.hpp"

using namespace lanshare;

static Message hello() {
  Message m;
  m.type = Type::Hello;
  m.version = kVersion;
  m.deviceId = "abc";
  m.name = "Phone";
  return m;
}

static Message about(Type type, const std::string& id = "t1") {
  Message m;
  m.type = type;
  m.transferId = id;
  if (type == Type::Offer) m.files = {{"a.txt", 5}};
  if (type == Type::Decline) m.reason = "busy";
  return m;
}

TEST(Frame, HandlesSplitAndJoinedBytes) {
  const std::string two = encodeFrame(hello()) + encodeFrame(about(Type::Offer));
  FrameDecoder decoder;
  int count = 0;
  for (char byte : two) {
    decoder.feed(&byte, 1);
    while (auto payload = decoder.next()) count += parseMessage(*payload).has_value();
  }
  EXPECT_EQ(count, 2);

  FrameDecoder joined;
  joined.feed(two.data(), two.size());
  EXPECT_TRUE(joined.next().has_value());
  EXPECT_TRUE(joined.next().has_value());
}

TEST(Frame, RejectsOversizedLength) {
  const char header[] = {0x7F, 0, 0, 0};
  FrameDecoder decoder;
  decoder.feed(header, 4);
  EXPECT_FALSE(decoder.next().has_value());
  EXPECT_TRUE(decoder.failed());
}

TEST(Parse, RejectsBadInput) {
  EXPECT_FALSE(parseMessage("not json"));
  EXPECT_FALSE(parseMessage("[]"));
  EXPECT_FALSE(parseMessage(R"({"type":"ACCEPT","transferId":5})"));
  EXPECT_FALSE(parseMessage(
      R"({"type":"OFFER","transferId":"t","files":[{"name":"../x","size":1}]})"));
}

static Session ready() {
  Session s;
  s.apply(hello(), Side::Host);
  s.apply(hello(), Side::Client);
  return s;
}

TEST(SessionTest, AcceptsAValidOffer) {
  Session s = ready();
  EXPECT_TRUE(s.apply(about(Type::Offer), Side::Host));
  EXPECT_TRUE(s.apply(about(Type::Accept), Side::Client));
  EXPECT_EQ(s.state(), State::Accepted);
}

TEST(SessionTest, RejectsWrongOrder) {
  Session s;
  EXPECT_FALSE(s.apply(about(Type::Offer), Side::Host));
  Session r = ready();
  EXPECT_FALSE(r.apply(about(Type::Accept), Side::Client));
}

TEST(SessionTest, IgnoresAcceptThatCrossesCancel) {
  Session s = ready();
  s.apply(about(Type::Offer), Side::Host);
  EXPECT_TRUE(s.apply(about(Type::Cancel), Side::Host));
  EXPECT_TRUE(s.apply(about(Type::Accept), Side::Client));
  EXPECT_EQ(s.state(), State::Ready);
}
