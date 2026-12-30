#include <asio.hpp>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>

#include "protocol/protocol.hpp"

using namespace lanshare;
using namespace std::chrono_literals;
using asio::ip::tcp;

struct Peer {
  Side me = Side::Host;
  tcp::iostream stream;
  Session session;
  FrameDecoder decoder;

  void send(const Message& message) {
    if (!session.apply(message, me)) throw std::runtime_error("message not allowed now");
    const std::string frame = encodeFrame(message);
    if (frame.empty()) throw std::runtime_error("message too large");
    stream.expires_after(5s);
    stream.write(frame.data(), static_cast<std::streamsize>(frame.size())).flush();
    if (!stream) throw std::runtime_error("connection lost");
  }

  Message receive(std::chrono::seconds timeout) {
    const Side other = me == Side::Host ? Side::Client : Side::Host;
    stream.expires_after(timeout);
    char byte = 0;
    while (stream.get(byte)) {
      decoder.feed(&byte, 1);
      if (const auto payload = decoder.next()) {
        const auto message = parseMessage(*payload);
        if (!message || !session.apply(*message, other)) {
          throw std::runtime_error("invalid message from peer");
        }
        return *message;
      }
      if (decoder.failed()) throw std::runtime_error("bad frame");
    }
    throw std::runtime_error("timed out or disconnected: " + stream.error().message());
  }
};

static Message hello(const std::string& name) {
  Message m;
  m.type = Type::Hello;
  m.version = kVersion;
  m.deviceId = "cli-" + name;
  m.name = name;
  return m;
}

// The client listens, one host at a time.
static void listen(unsigned short port) {
  asio::io_context io;
  tcp::acceptor acceptor(io, tcp::endpoint(tcp::v4(), port));
  std::cout << "Listening on port " << port << std::endl;

  for (;;) {
    Peer peer;
    peer.me = Side::Client;
    acceptor.accept(peer.stream.socket());
    try {
      const Message theirs = peer.receive(5s);
      peer.send(hello("client"));
      const Message offer = peer.receive(5s);
      if (offer.type != Type::Offer) throw std::runtime_error("expected an offer");

      std::cout << theirs.name << " wants to send:\n";
      for (const auto& f : offer.files) std::cout << "  " << f.name << " (" << f.size << " bytes)\n";
      std::cout << "Accept? [y/n] " << std::flush;
      std::string answer;
      std::getline(std::cin, answer);

      Message reply;
      reply.type = answer == "y" ? Type::Accept : Type::Decline;
      reply.transferId = offer.transferId;
      if (reply.type == Type::Decline) reply.reason = "declined by user";
      peer.send(reply);
    } catch (const std::exception& error) {
      std::cout << "Error: " << error.what() << std::endl;
    }
  }
}

// The host connects and offers one file.
static void offerFile(const std::string& ip, const std::string& port,
                      const std::filesystem::path& path) {
  Message offer;
  offer.type = Type::Offer;
  offer.transferId = std::to_string(std::random_device{}());
  offer.files = {{path.filename().string(), std::filesystem::file_size(path)}};

  Peer peer;
  peer.stream.expires_after(5s);
  peer.stream.connect(ip, port);
  if (!peer.stream) throw std::runtime_error("cannot connect: " + peer.stream.error().message());

  peer.send(hello("host"));
  peer.receive(5s);
  peer.send(offer);
  std::cout << "Waiting for an answer..." << std::endl;

  try {
    const Message reply = peer.receive(60s);
    if (reply.type == Type::Accept) std::cout << "Accepted\n";
    else if (reply.type == Type::Decline) std::cout << "Declined: " << reply.reason << "\n";
    else std::cout << "Cancelled or failed\n";
  } catch (const std::exception&) {
    Message cancel;
    cancel.type = Type::Cancel;
    cancel.transferId = offer.transferId;
    peer.stream.clear();
    peer.send(cancel);
    std::cout << "No answer, offer cancelled\n";
  }
}

int main(int argc, char** argv) {
  try {
    const std::string mode = argc > 1 ? argv[1] : "";
    if (mode == "listen" && argc == 3) {
      listen(static_cast<unsigned short>(std::stoi(argv[2])));
    } else if (mode == "send" && argc == 5) {
      offerFile(argv[2], argv[3], argv[4]);
    } else {
      std::cerr << "usage: lanshare listen <port>\n       lanshare send <ip> <port> <file>\n";
      return 1;
    }
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }
  return 0;
}