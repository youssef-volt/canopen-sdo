// An SDO client: read and write objects on one node, and drive its NMT state.
#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

#include "canopen/bus.hpp"
#include "canopen/frame.hpp"

namespace canopen {

struct SdoError : std::runtime_error {
  SdoError(AbortCode c, const std::string& what) : std::runtime_error(what), code(c) {}
  AbortCode code;
  bool timeout = false;
};

class Client {
 public:
  // `max_rounds` is how many bus pumps a request waits for an answer. It is a
  // count rather than a wall clock on purpose: a simulated bus has no latency,
  // and a test that sleeps is a test that fails on a loaded runner.
  Client(Bus& bus, std::uint8_t node, std::size_t max_rounds = 8);

  std::uint32_t upload(std::uint16_t index, std::uint8_t subindex);
  void download(std::uint16_t index, std::uint8_t subindex, std::uint32_t value, std::uint8_t size);

  void nmt(NmtCommand command);
  // The state a heartbeat says the node is in, or Unknown when none arrives.
  NmtState heartbeat_state();

  std::size_t requests() const { return requests_; }

 private:
  Frame transact(const Frame& request, bool expect_reply);

  Bus& bus_;
  std::uint8_t node_;
  std::size_t max_rounds_;
  std::size_t requests_ = 0;
  bool have_reply_ = false;
  Frame reply_;
  NmtState last_heartbeat_ = NmtState::Unknown;
};

}  // namespace canopen
