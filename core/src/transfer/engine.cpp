#include "transfer/engine.hpp"

#include <algorithm>
#include <asio.hpp>
#include <blake3.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstdio>
#include <chrono>
#include <deque>
#include <future>
#include <random>
#include <set>
#include <thread>

namespace lanshare {
namespace {
namespace fs = std::filesystem;
using asio::ip::tcp;
using namespace std::chrono_literals;
struct Connection;
}  // namespace

struct Engine::Impl {
  asio::io_context io;
  asio::executor_work_guard<asio::io_context::executor_type> work{io.get_executor()};
  tcp::acceptor acceptor{io};
  std::set<std::shared_ptr<Connection>> connections;
  std::string name;
  std::string downloadDir;
  std::function<void(const Offer&)> onOffer;
  std::function<void(const Answer&)> onAnswer;
  std::thread thread;

  // Runs f on the network thread and waits for its result.
  template <class F>
  auto run(F f) -> decltype(f()) {
    std::packaged_task<decltype(f())()> task(std::move(f));
    auto result = task.get_future();
    asio::dispatch(io, [&task] { task(); });
    return result.get();
  }

  void accept();
  void closeAll();
  void handle(Connection& c, const Message& m);
};

namespace {

Message make(Type type, const std::string& transferId = {}) {
  Message m;
  m.type = type;
  m.transferId = transferId;
  return m;
}

struct Connection : std::enable_shared_from_this<Connection> {
  Engine::Impl& owner;
  tcp::socket socket;
  asio::steady_timer timer;
  Side me;
  Session session;
  FrameDecoder decoder;
  std::vector<char> chunk = std::vector<char>(256 * 1024);
  std::deque<std::string> outbox;
  std::string id, peerName;
  FileInfo file;
  bool reported = false, finishing = false, closed = false;

  std::string path;  // host: file to send
  
  std::FILE* in = nullptr;
  ~Connection() { if (in) std::fclose(in); }

  void openSource() {
    if (path.empty()) return;
    if (path.rfind("fd:", 0) == 0) in = fdopen(std::stoi(path.substr(3)), "rb");
    else in = std::fopen(path.c_str(), "rb");
  }

  std::ofstream out;
  fs::path part, target;  // client: temporary and final names
  std::vector<char> block;
  std::string tail;  // the hash that follows the file bytes
  std::uint64_t left = 0;
  bool receiving = false;
  blake3_hasher hasher{};

  Connection(Engine::Impl& o, tcp::socket s, Side side)
      : owner(o), socket(std::move(s)), timer(o.io), me(side) {}

  void report(const std::string& result) {
    if (reported || id.empty()) return;
    reported = true;
    owner.onAnswer({id, result});
  }

  void close(const std::string& reason) {
    if (closed) return;
    closed = true;
    auto self = shared_from_this();
    timer.cancel();
    asio::error_code ignored;
    socket.close(ignored);
    if (!part.empty()) {  // unfinished download
      out.close();
      std::error_code removeError;
      fs::remove(part, removeError);
    }
    report(reason);
    owner.connections.erase(self);
  }

  // Close once everything queued has been written.
  void finish() {
    finishing = true;
    expire(5s);
    if (outbox.empty()) close("done");
  }

  void expire(std::chrono::seconds after) {
    timer.expires_after(after);
    timer.async_wait([self = shared_from_this()](asio::error_code error) {
      if (error || self->closed) return;
      if (self->timer.expiry() > std::chrono::steady_clock::now()) return;
      if (!self->finishing && self->me == Side::Host && self->session.state() == State::Offered) {
        self->send(make(Type::Cancel, self->id));
        self->report("timed out");
        self->finish();
      } else {
        self->close("timed out");
      }
    });
  }

  void send(const Message& message) {
    if (closed) return;
    const std::string frame = encodeFrame(message);
    if (frame.empty() || !session.apply(message, me)) return close("failed: cannot send");
    outbox.push_back(frame);
    if (outbox.size() == 1) write();
  }

  void write() {
    asio::async_write(socket, asio::buffer(outbox.front()),
                      [self = shared_from_this()](asio::error_code error, std::size_t) {
      if (self->closed) return;
      if (error) return self->close("failed: connection lost");
      self->outbox.pop_front();
      if (!self->outbox.empty()) self->write();
      else if (self->finishing) self->close("done");
    });
  }

  void fail(const std::string& why) {
    Message m = make(Type::Error);
    m.code = "transfer";
    m.text = why;
    send(m);
    report("failed: " + why);
    finish();
  }

  void startSending() {
    if (!in) return fail("sender cannot open the file");
    blake3_hasher_init(&hasher);
    left = file.size;
    block.resize(256 * 1024);
    sendBlock();
  }

  void sendBlock() {
    expire(30s);  // idle limit, restarted for every block
    std::size_t size = static_cast<std::size_t>(std::min<std::uint64_t>(left, block.size()));
    const bool last = size == 0;
    if (last) {
      size = BLAKE3_OUT_LEN;
      blake3_hasher_finalize(&hasher, reinterpret_cast<std::uint8_t*>(block.data()), size);
    } else {
      if (std::fread(block.data(), 1, size, in) != size) return close("failed: file changed");
      blake3_hasher_update(&hasher, block.data(), size);
      left -= size;
    }
    asio::async_write(socket, asio::buffer(block.data(), size),
                      [self = shared_from_this(), last](asio::error_code error, std::size_t) {
      if (self->closed || self->finishing) return;
      if (error) return self->close("failed: connection lost");
      if (!last) self->sendBlock();  // otherwise wait for DONE
    });
  }

  void startReceiving() {
    target = fs::path(owner.downloadDir) / file.name;
    std::error_code ignored;
    if (fs::exists(target, ignored)) {  // never overwrite
      target = fs::path(owner.downloadDir) / (id + "-" + file.name);
    }
    part = target;
    part += ".part";
    out.open(part, std::ios::binary);
    if (!out) return fail("receiver cannot create the file");
    blake3_hasher_init(&hasher);
    left = file.size;
    receiving = true;
    expire(30s);
  }

  void consume(const char* data, std::size_t size) {
    expire(30s);
    const auto take = static_cast<std::size_t>(std::min<std::uint64_t>(left, size));
    out.write(data, static_cast<std::streamsize>(take));
    if (!out) return fail("receiver cannot write (disk full?)");
    blake3_hasher_update(&hasher, data, take);
    left -= take;
    tail.append(data + take, size - take);
    if (left > 0 || tail.size() < BLAKE3_OUT_LEN) return;

    receiving = false;
    out.close();
    std::string hash(BLAKE3_OUT_LEN, '\0');
    blake3_hasher_finalize(&hasher, reinterpret_cast<std::uint8_t*>(hash.data()), hash.size());
    if (!out || tail != hash) return fail("file is corrupt");
    std::error_code error;
    fs::rename(part, target, error);
    if (error) return fail("cannot save the file");
    part.clear();
    send(make(Type::Done, id));
    report("completed");
    finish();
  }

  void read() {
    if (closed) return;
    socket.async_read_some(asio::buffer(chunk),
                           [self = shared_from_this()](asio::error_code error, std::size_t size) {
      if (self->closed) return;
      if (error) return self->close("failed: disconnected");
      if (self->receiving) {
        self->consume(self->chunk.data(), size);
        return self->read();  // read() does nothing once closed
      }
      self->decoder.feed(self->chunk.data(), size);
      const Side other = self->me == Side::Host ? Side::Client : Side::Host;
      while (auto payload = self->decoder.next()) {
        const auto message = parseMessage(*payload);
        if (!message || !self->session.apply(*message, other)) {
          return self->close("failed: invalid message");
        }
        self->owner.handle(*self, *message);
        if (self->closed) return;
      }
      if (self->decoder.failed()) return self->close("failed: bad frame");
      self->read();
    });
  }
};

}  // namespace

void Engine::Impl::handle(Connection& c, const Message& m) {
  if (m.type == Type::Error) return c.close("failed: " + m.text);
  if (m.type == Type::Cancel) return c.close("cancelled");

  if (m.type == Type::Hello) {
    Message reply;
    if (c.me == Side::Client) {
      c.peerName = m.name;
      reply.type = Type::Hello;
      reply.version = kVersion;
      reply.deviceId = name;
      reply.name = name;
      c.expire(5s);
    } else {
      reply = make(Type::Offer, c.id);
      reply.files = {c.file};
      c.expire(60s);
    }
    c.send(reply);
  } else if (m.type == Type::Offer) {
    c.id = m.transferId;
    c.file = m.files.front();
    c.expire(60s);
    onOffer({c.id, c.peerName, m.files});
  } else if (m.type == Type::Accept && !c.path.empty()) {
    c.startSending();
  } else if (m.type == Type::Accept || m.type == Type::Decline) {
    c.report(m.type == Type::Accept ? "accepted" : "declined");
    c.finish();
  } else if (m.type == Type::Done) {
    c.report("completed");
    c.finish();
  }
}

void Engine::Impl::accept() {
  acceptor.async_accept([this](asio::error_code error, tcp::socket socket) {
    if (error) return;
    auto c = std::make_shared<Connection>(*this, std::move(socket), Side::Client);
    connections.insert(c);
    c->expire(5s);
    c->read();
    accept();
  });
}

void Engine::Impl::closeAll() {
  asio::error_code ignored;
  acceptor.close(ignored);
  const auto copy = connections;
  for (const auto& c : copy) c->close("cancelled");
}

Engine::Engine(std::string deviceName, std::function<void(const Offer&)> onOffer,
               std::function<void(const Answer&)> onAnswer)
    : impl_(std::make_unique<Impl>()) {
  impl_->name = std::move(deviceName);
  impl_->onOffer = std::move(onOffer);
  impl_->onAnswer = std::move(onAnswer);
  impl_->thread = std::thread([impl = impl_.get()] { impl->io.run(); });
}

Engine::~Engine() {
  stop();
  impl_->work.reset();
  impl_->io.stop();
  impl_->thread.join();
}

std::uint16_t Engine::listen(std::uint16_t port) {
  return impl_->run([this, port] {
    asio::error_code ignored;
    impl_->acceptor.close(ignored);
    impl_->acceptor = tcp::acceptor(impl_->io, tcp::endpoint(tcp::v4(), port));
    impl_->accept();
    return static_cast<std::uint16_t>(impl_->acceptor.local_endpoint().port());
  });
}

std::string Engine::sendOffer(const std::string& ip, std::uint16_t port, FileInfo file,
                              std::string path) {
  const std::string id = std::to_string(std::random_device{}());
  asio::post(impl_->io, [impl = impl_.get(), id, ip, port, file, path] {
    auto c = std::make_shared<Connection>(*impl, tcp::socket(impl->io), Side::Host);
    c->id = id;
    c->file = file;
    c->path = path;
    c->openSource();
    impl->connections.insert(c);

    asio::error_code error;
    const auto address = asio::ip::make_address(ip, error);
    if (error) return c->close("failed: bad address");

    c->expire(5s);
    c->socket.async_connect(tcp::endpoint(address, port), [c](asio::error_code failed) {
      if (c->closed) return;
      if (failed) return c->close("failed: cannot connect");
      Message hello = make(Type::Hello);
      hello.version = kVersion;
      hello.deviceId = c->owner.name;
      hello.name = c->owner.name;
      c->send(hello);
      c->read();
    });
  });
  return id;
}

void Engine::respond(const std::string& transferId, bool accept) {
  asio::post(impl_->io, [impl = impl_.get(), transferId, accept] {
    for (const auto& found : impl->connections) {
      if (found->me != Side::Client || found->id != transferId ||
          found->session.state() != State::Offered) {
        continue;
      }
      const auto c = found;  // finish() may remove it from the set
      Message reply = make(accept ? Type::Accept : Type::Decline, transferId);
      if (!accept) reply.reason = "declined by user";
      c->send(reply);
      if (accept && !impl->downloadDir.empty()) return c->startReceiving();
      c->reported = true;
      c->finish();
      return;
    }
  });
}

void Engine::setDownloadDir(std::string dir) {
  impl_->run([this, &dir] { impl_->downloadDir = std::move(dir); });
}

void Engine::stop() {
  impl_->run([this] { impl_->closeAll(); });
}

}  // namespace lanshare