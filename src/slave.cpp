#include "canopen/slave.hpp"

namespace canopen {

Slave::Slave(Bus& bus, std::uint8_t node) : bus_(bus), node_(node) {
  bus_.add_node(node_, [this](const Frame& f) { on_frame(f); });
  // NMT is broadcast on identifier 0, so a slave has to listen there too.
  bus_.add_node(0, [this](const Frame& f) {
    if (f.id == static_cast<std::uint32_t>(Function::Nmt)) on_frame(f);
  });
}

void Slave::add(std::uint16_t index, std::uint8_t subindex, std::uint32_t value, std::uint8_t size,
                bool writable) {
  od_[{index, subindex}] = OdEntry{value, size, writable};
}

std::uint32_t Slave::value(std::uint16_t index, std::uint8_t subindex) const {
  const OdEntry* entry = find(index, subindex);
  return entry == nullptr ? 0 : entry->value;
}

const OdEntry* Slave::find(std::uint16_t index, std::uint8_t subindex) const {
  const auto it = od_.find({index, subindex});
  return it == od_.end() ? nullptr : &it->second;
}

void Slave::heartbeat() {
  Frame f;
  f.id = cob_id(Function::Heartbeat, node_);
  f.len = 1;
  f.data[0] = static_cast<std::uint8_t>(state_);
  bus_.send(f);
}

void Slave::reply_sdo(const Frame& request, const std::vector<std::uint8_t>& payload) {
  Frame reply;
  reply.id = cob_id(Function::SdoTransmit, node_);
  reply.len = static_cast<std::uint8_t>(payload.size());
  for (std::size_t i = 0; i < payload.size() && i < 8; ++i) reply.data[i] = payload[i];
  bus_.send(reply);
  (void)request;
}

void Slave::abort_sdo(const Frame& request, AbortCode code) {
  ++aborts_;
  std::vector<std::uint8_t> payload(8, 0);
  payload[0] = 0x80;
  payload[1] = request.data[1];
  payload[2] = request.data[2];
  payload[3] = request.data[3];
  put_u32(&payload[4], static_cast<std::uint32_t>(code));
  reply_sdo(request, payload);
}

void Slave::on_frame(const Frame& frame) {
  // NMT is broadcast: the identifier is 0x000 and the node id is in byte 1.
  if (frame.id == static_cast<std::uint32_t>(Function::Nmt) && frame.len >= 2) {
    const std::uint8_t target = frame.data[1];
    if (target != 0 && target != node_) return;
    ++nmt_commands_;
    switch (static_cast<NmtCommand>(frame.data[0])) {
      case NmtCommand::Start:
        state_ = NmtState::Operational;
        break;
      case NmtCommand::Stop:
        state_ = NmtState::Stopped;
        break;
      case NmtCommand::EnterPreOperational:
        state_ = NmtState::PreOperational;
        break;
      case NmtCommand::ResetNode:
      case NmtCommand::ResetCommunication:
        state_ = NmtState::PreOperational;
        break;
    }
    return;
  }

  if (frame.id != cob_id(Function::SdoReceive, node_) || frame.len != 8) return;

  const std::uint8_t command = frame.data[0];
  const std::uint16_t index = static_cast<std::uint16_t>((frame.data[2] << 8) | frame.data[1]);
  const std::uint8_t subindex = frame.data[3];

  switch (command) {
    case 0x40: {  // upload request
      const OdEntry* entry = find(index, subindex);
      if (entry == nullptr) {
        abort_sdo(frame, AbortCode::ObjectDoesNotExist);
        return;
      }
      ++uploads_;
      std::vector<std::uint8_t> payload(8, 0);
      // 0x4F one byte, 0x4B two, 0x43 four: the command byte says how many of
      // the four data bytes are meaningful.
      switch (entry->size) {
        case 1:
          payload[0] = 0x4F;
          payload[4] = static_cast<std::uint8_t>(entry->value);
          break;
        case 2:
          payload[0] = 0x4B;
          payload[4] = static_cast<std::uint8_t>(entry->value & 0xFF);
          payload[5] = static_cast<std::uint8_t>((entry->value >> 8) & 0xFF);
          break;
        default:
          payload[0] = 0x43;
          put_u32(&payload[4], entry->value);
          break;
      }
      payload[1] = frame.data[1];
      payload[2] = frame.data[2];
      payload[3] = frame.data[3];
      reply_sdo(frame, payload);
      return;
    }
    case 0x23:  // download, four bytes
    case 0x27:  // download, three bytes (not a size CANopen uses, refused)
    case 0x2B:  // download, two bytes
    case 0x2F: {  // download, one byte
      const OdEntry* entry = find(index, subindex);
      if (entry == nullptr) {
        abort_sdo(frame, AbortCode::ObjectDoesNotExist);
        return;
      }
      if (!entry->writable) {
        abort_sdo(frame, AbortCode::ReadOnlyObject);
        return;
      }
      if (command == 0x27) {
        abort_sdo(frame, AbortCode::CommandSpecifierInvalid);
        return;
      }
      const std::uint8_t want = command == 0x2F ? 1 : (command == 0x2B ? 2 : 4);
      if (want > entry->size) {
        abort_sdo(frame, AbortCode::ValueRangeExceeded);
        return;
      }
      std::uint32_t value = 0;
      for (int i = 0; i < want; ++i) {
        value |= static_cast<std::uint32_t>(frame.data[4 + i]) << (8 * i);
      }
      od_[{index, subindex}].value = value;
      ++downloads_;
      const std::vector<std::uint8_t> payload{0x60, frame.data[1], frame.data[2], frame.data[3], 0, 0, 0, 0};
      reply_sdo(frame, payload);
      return;
    }
    case 0x80:  // an abort from the client: nothing to answer
      return;
    default:
      abort_sdo(frame, AbortCode::CommandSpecifierInvalid);
      return;
  }
}

}  // namespace canopen
