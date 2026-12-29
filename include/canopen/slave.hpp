// A CANopen slave with a small object dictionary: the device the client is
// tested against, and the device `canopen-sdo --simulate` talks to.
#pragma once

#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

#include "canopen/bus.hpp"
#include "canopen/frame.hpp"

namespace canopen {

struct OdEntry {
  std::uint32_t value = 0;
  std::uint8_t size = 4;  // 1, 2 or 4 bytes, the expedited sizes
  bool writable = false;
};

class Slave {
 public:
  Slave(Bus& bus, std::uint8_t node);

  void add(std::uint16_t index, std::uint8_t subindex, std::uint32_t value, std::uint8_t size,
           bool writable);

  NmtState state() const { return state_; }
  void set_state(NmtState state) { state_ = state; }

  // Emit one heartbeat frame carrying the current state.
  void heartbeat();

  std::uint32_t value(std::uint16_t index, std::uint8_t subindex) const;

  std::size_t uploads() const { return uploads_; }
  std::size_t downloads() const { return downloads_; }
  std::size_t aborts() const { return aborts_; }
  std::size_t nmt_commands() const { return nmt_commands_; }

 private:
  void on_frame(const Frame& frame);
  void reply_sdo(const Frame& request, const std::vector<std::uint8_t>& payload);
  void abort_sdo(const Frame& request, AbortCode code);
  const OdEntry* find(std::uint16_t index, std::uint8_t subindex) const;

  Bus& bus_;
  std::uint8_t node_;
  NmtState state_ = NmtState::PreOperational;
  std::map<std::pair<std::uint16_t, std::uint8_t>, OdEntry> od_;
  std::size_t uploads_ = 0;
  std::size_t downloads_ = 0;
  std::size_t aborts_ = 0;
  std::size_t nmt_commands_ = 0;
};

}  // namespace canopen
