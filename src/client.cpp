#include "canopen/client.hpp"

#include <string>

namespace canopen {

Client::Client(Bus& bus, std::uint8_t node, std::size_t max_rounds)
    : bus_(bus), node_(node), max_rounds_(max_rounds) {
  // The client listens to the slave's answer identifier, not its own.
  bus_.add_node(node_, [this](const Frame& f) {
    if (f.id == cob_id(Function::SdoTransmit, node_)) {
      reply_ = f;
      have_reply_ = true;
    } else if (f.id == cob_id(Function::Heartbeat, node_) && f.len >= 1) {
      last_heartbeat_ = static_cast<NmtState>(f.data[0]);
      reply_ = f;
      have_reply_ = true;
    }
  });
}

Frame Client::transact(const Frame& request, bool expect_reply) {
  ++requests_;
  have_reply_ = false;
  bus_.send(request);
  for (std::size_t i = 0; i < max_rounds_; ++i) {
    bus_.pump(1);
    if (have_reply_) return reply_;
  }
  if (expect_reply) {
    SdoError error(AbortCode::None, "no answer from node " + std::to_string(node_));
    error.timeout = true;
    throw error;
  }
  return Frame{};
}

namespace {
std::vector<std::uint8_t> sdo_header(std::uint8_t command, std::uint16_t index, std::uint8_t subindex) {
  return {command, static_cast<std::uint8_t>(index & 0xFF), static_cast<std::uint8_t>(index >> 8),
          subindex, 0, 0, 0, 0};
}
}  // namespace

std::uint32_t Client::upload(std::uint16_t index, std::uint8_t subindex) {
  Frame request;
  request.id = cob_id(Function::SdoReceive, node_);
  request.len = 8;
  const std::vector<std::uint8_t> payload = sdo_header(0x40, index, subindex);
  for (std::size_t i = 0; i < payload.size(); ++i) request.data[i] = payload[i];

  const Frame reply = transact(request, true);
  if (reply.len < 8) throw SdoError(AbortCode::CommandSpecifierInvalid, "short SDO answer");
  if (reply.data[0] == 0x80) {
    const auto code = static_cast<AbortCode>(get_u32(&reply.data[4]));
    throw SdoError(code, std::string("aborted: ") + abort_name(code));
  }
  switch (reply.data[0]) {
    case 0x4F:
      return reply.data[4];
    case 0x4B:
      return static_cast<std::uint32_t>(reply.data[4]) |
             (static_cast<std::uint32_t>(reply.data[5]) << 8);
    case 0x43:
      return get_u32(&reply.data[4]);
    default:
      throw SdoError(AbortCode::CommandSpecifierInvalid,
                     "unexpected upload answer 0x" + std::to_string(reply.data[0]));
  }
}

void Client::download(std::uint16_t index, std::uint8_t subindex, std::uint32_t value,
                      std::uint8_t size) {
  Frame request;
  request.id = cob_id(Function::SdoReceive, node_);
  request.len = 8;
  std::uint8_t command = 0;
  switch (size) {
    case 1:
      command = 0x2F;
      break;
    case 2:
      command = 0x2B;
      break;
    case 4:
      command = 0x23;
      break;
    default:
      throw SdoError(AbortCode::CommandSpecifierInvalid, "expedited sizes are 1, 2 or 4 bytes");
  }
  const std::vector<std::uint8_t> payload = sdo_header(command, index, subindex);
  for (std::size_t i = 0; i < payload.size(); ++i) request.data[i] = payload[i];
  for (std::uint8_t i = 0; i < size; ++i) {
    request.data[4 + i] = static_cast<std::uint8_t>((value >> (8 * i)) & 0xFF);
  }

  const Frame reply = transact(request, true);
  if (reply.len < 4) throw SdoError(AbortCode::CommandSpecifierInvalid, "short SDO answer");
  if (reply.data[0] == 0x80) {
    const AbortCode code = static_cast<AbortCode>(
        reply.len >= 8 ? get_u32(&reply.data[4]) : static_cast<std::uint32_t>(AbortCode::None));
    throw SdoError(code, std::string("aborted: ") + abort_name(code));
  }
  if (reply.data[0] != 0x60) {
    throw SdoError(AbortCode::CommandSpecifierInvalid,
                   "unexpected download answer 0x" + std::to_string(reply.data[0]));
  }
}

void Client::nmt(NmtCommand command) {
  Frame frame;
  frame.id = static_cast<std::uint32_t>(Function::Nmt);
  frame.len = 2;
  frame.data[0] = static_cast<std::uint8_t>(command);
  frame.data[1] = node_;
  ++requests_;
  bus_.send(frame);
  bus_.pump(1);
}

NmtState Client::heartbeat_state() {
  // A heartbeat is unsolicited, so this sends nothing: it drains the bus and
  // reports the last heartbeat it saw. Sending a frame here would put the
  // client's own bytes in the queue and read them back as an answer.
  last_heartbeat_ = NmtState::Unknown;
  for (std::size_t i = 0; i < max_rounds_; ++i) {
    bus_.pump(1);
  }
  return last_heartbeat_;
}

}  // namespace canopen
