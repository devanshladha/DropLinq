#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <future>
#include <iostream>
#include <mutex>

#include "transfer/engine.hpp"

using namespace lanshare;

int main(int argc, char** argv) {
  const std::string mode = argc > 1 ? argv[1] : "";
  std::mutex mutex;
  std::condition_variable arrived;
  std::deque<Offer> offers;
  std::promise<std::string> answer;
  std::chrono::steady_clock::time_point started;
  std::uint64_t bytes = 0;

  try {
    Engine engine(
        mode == "listen" ? "client" : "host",
        [&](const Offer& offer) {
          std::lock_guard lock(mutex);
          offers.push_back(offer);
          arrived.notify_one();
        },
        [&](const Answer& a) {
          if (mode == "send") answer.set_value(a.result);
          else {
            std::cout << "Transfer " << a.result << std::endl;
            if (a.result == "completed") {
              const std::chrono::duration<double> t = std::chrono::steady_clock::now() - started;
              std::cout << bytes / 1e6 / t.count() << " MB/s" << std::endl;
            }
          }
        });

    if (mode == "listen" && argc == 3) {
      std::filesystem::create_directories("received");
      engine.setDownloadDir("received");
      const auto port = engine.listen(static_cast<std::uint16_t>(std::stoi(argv[2])));
      std::cout << "Listening on port " << port << std::endl;
      for (;;) {
        std::unique_lock lock(mutex);
        arrived.wait(lock, [&] { return !offers.empty(); });
        const Offer offer = offers.front();
        offers.pop_front();
        lock.unlock();

        std::cout << offer.from << " wants to send " << offer.files[0].name << " ("
                  << offer.files[0].size << " bytes). Accept? [y/n] " << std::flush;
        std::string reply;
        if (!std::getline(std::cin, reply)) break;
        bytes = offer.files[0].size;
        started = std::chrono::steady_clock::now();
        engine.respond(offer.transferId, reply == "y");
      }
    } else if (mode == "send" && argc == 5) {
      const std::filesystem::path path = argv[4];
      auto result = answer.get_future();
      engine.sendOffer(argv[2], static_cast<std::uint16_t>(std::stoi(argv[3])),
                       {path.filename().string(), std::filesystem::file_size(path)}, path.string());
      std::cout << "Result: " << result.get() << std::endl;
    } else {
      std::cerr << "usage: lanshare listen <port> | lanshare send <ip> <port> <file>\n";
      return 1;
    }
  } catch (const std::exception& error) {
    std::cerr << "Error: " << error.what() << "\n";
    return 1;
  }
  return 0;
}