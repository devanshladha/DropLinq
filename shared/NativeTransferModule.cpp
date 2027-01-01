#include "NativeTransferModule.h"

#include <cstdint>
#include <stdexcept>

namespace facebook::react {

NativeTransferModule::NativeTransferModule(std::shared_ptr<CallInvoker> jsInvoker)
    : NativeTransferCxxSpec(std::move(jsInvoker)) {}

double NativeTransferModule::listen(jsi::Runtime&, std::string deviceName) {
  if (!engine_) {
    engine_ = std::make_unique<lanshare::Engine>(
        std::move(deviceName),
        [this](const lanshare::Offer& o) {
          const auto& file = o.files.front();
          emitOnOfferReceived(
              JsOffer{o.transferId, o.from, file.name, static_cast<double>(file.size)});
        },
        [this](const lanshare::Answer& a) {
          emitOnOfferAnswered(JsAnswer{a.transferId, a.result});
        });
  }
  return engine_->listen();
}

std::string NativeTransferModule::sendOffer(jsi::Runtime&, std::string host, double port,
                                            std::string fileName, double size, std::string path) {
  if (!engine_) throw std::runtime_error("call listen() first");
  if (port < 1 || port > 65535 || size < 0) throw std::runtime_error("bad port or size");
  return engine_->sendOffer(host, static_cast<std::uint16_t>(port),
                            {std::move(fileName), static_cast<std::uint64_t>(size)}, std::move(path));
}

void NativeTransferModule::setDownloadDir(jsi::Runtime&, std::string dir) {
  if (engine_) engine_->setDownloadDir(std::move(dir));
}

void NativeTransferModule::respond(jsi::Runtime&, std::string transferId, bool accept) {
  if (engine_) engine_->respond(transferId, accept);
}

void NativeTransferModule::stop(jsi::Runtime&) {
  if (engine_) engine_->stop();
}

}  // namespace facebook::react