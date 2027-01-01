#pragma once
#include <NativeDiscoverySpecJSI.h>

#include <memory>
#include <string>

#include "transfer/engine.hpp"

namespace facebook::react {

// Codegen creates these templates from Offer and Answer in your spec.
using JsOffer = NativeTransferOffer<std::string, std::string, std::string, double>;
template <>
struct Bridging<JsOffer> : NativeTransferOfferBridging<JsOffer> {};

using JsAnswer = NativeTransferAnswer<std::string, std::string>;
template <>
struct Bridging<JsAnswer> : NativeTransferAnswerBridging<JsAnswer> {};

class NativeTransferModule : public NativeTransferCxxSpec<NativeTransferModule> {
 public:
  explicit NativeTransferModule(std::shared_ptr<CallInvoker> jsInvoker);

  double listen(jsi::Runtime& rt, std::string deviceName);
  std::string sendOffer(jsi::Runtime& rt, std::string host, double port,
                        std::string fileName, double size, std::string path);
  void setDownloadDir(jsi::Runtime& rt, std::string dir);
  void respond(jsi::Runtime& rt, std::string transferId, bool accept);
  void stop(jsi::Runtime& rt);

 private:
  std::unique_ptr<lanshare::Engine> engine_;  // created by the first listen()
};

}  // namespace facebook::react