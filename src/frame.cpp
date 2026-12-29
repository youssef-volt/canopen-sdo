#include "canopen/frame.hpp"

namespace canopen {

std::uint32_t cob_id(Function function, std::uint8_t node) {
  return static_cast<std::uint32_t>(function) + node;
}

std::uint8_t node_of(const Frame& frame) { return static_cast<std::uint8_t>(frame.id & 0x7F); }

const char* nmt_state_name(NmtState state) {
  switch (state) {
    case NmtState::BootUp: return "boot-up";
    case NmtState::Stopped: return "stopped";
    case NmtState::Operational: return "operational";
    case NmtState::PreOperational: return "pre-operational";
    case NmtState::Unknown: return "unknown";
  }
  return "unknown";
}

const char* abort_name(AbortCode code) {
  switch (code) {
    case AbortCode::None: return "none";
    case AbortCode::ToggleBitNotAlternated: return "toggle bit not alternated";
    case AbortCode::CommandSpecifierInvalid: return "command specifier invalid";
    case AbortCode::OutOfMemory: return "out of memory";
    case AbortCode::ObjectDoesNotExist: return "object does not exist";
    case AbortCode::WriteOnlyObject: return "write-only object";
    case AbortCode::ReadOnlyObject: return "read-only object";
    case AbortCode::SubindexDoesNotExist: return "subindex does not exist";
    case AbortCode::ValueRangeExceeded: return "value range exceeded";
  }
  return "unknown abort code";
}

void set_payload(Frame& frame, const std::vector<std::uint8_t>& payload) {
  const std::size_t count = payload.size() < 8 ? payload.size() : 8;
  for (std::size_t i = 0; i < count; ++i) frame.data[i] = payload[i];
  frame.len = static_cast<std::uint8_t>(count);
}

std::uint32_t get_u32(const std::uint8_t* p) {
  return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

void put_u32(std::uint8_t* p, std::uint32_t v) {
  p[0] = static_cast<std::uint8_t>(v & 0xFF);
  p[1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
  p[2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
  p[3] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
}

}  // namespace canopen
