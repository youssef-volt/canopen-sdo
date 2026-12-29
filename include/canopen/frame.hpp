// CAN frames and the CANopen identifiers derived from a node id.
//
// CANopen puts almost everything in the 11-bit identifier: the function code is
// the top four bits and the node id is the bottom seven. Getting that arithmetic
// wrong means talking to a device that never answers, with no error to show for
// it, so it is a function here rather than a literal at every call site.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace canopen {

struct Frame {
  std::uint32_t id = 0;
  std::uint8_t len = 0;
  std::array<std::uint8_t, 8> data{};
};

// Function codes from CiA 301, in the top four bits of the identifier.
enum class Function : std::uint16_t {
  Nmt = 0x000,
  Sync = 0x080,
  Emcy = 0x080,  // + node id
  Time = 0x100,
  SdoTransmit = 0x580,  // the slave's answers
  SdoReceive = 0x600,   // the client's requests
  Heartbeat = 0x700,
};

// The identifier a node uses for a function. `node` is 1..127; 0 is the
// broadcast address and is only valid for NMT.
std::uint32_t cob_id(Function function, std::uint8_t node);

// Which node a frame came from, or 0 when the identifier carries no node id.
std::uint8_t node_of(const Frame& frame);

// NMT command specifiers.
enum class NmtCommand : std::uint8_t {
  Start = 0x01,
  Stop = 0x02,
  EnterPreOperational = 0x80,
  ResetNode = 0x81,
  ResetCommunication = 0x82,
};

// The NMT state machine's states, as reported in a heartbeat byte 0.
enum class NmtState : std::uint8_t {
  BootUp = 0x00,
  Stopped = 0x04,
  Operational = 0x05,
  PreOperational = 0x7F,
  Unknown = 0xFF,
};

const char* nmt_state_name(NmtState state);

// SDO abort codes from CiA 301. The ones a client actually meets.
enum class AbortCode : std::uint32_t {
  None = 0x00000000,
  ToggleBitNotAlternated = 0x05030000,
  CommandSpecifierInvalid = 0x05040001,
  OutOfMemory = 0x05040005,
  ObjectDoesNotExist = 0x06020000,
  WriteOnlyObject = 0x06010001,
  ReadOnlyObject = 0x06010002,
  SubindexDoesNotExist = 0x06090011,
  ValueRangeExceeded = 0x06090030,
};

const char* abort_name(AbortCode code);

// Little-endian helpers: CANopen carries object values least significant byte
// first inside the SDO payload, which is the opposite of Modbus and a common
// place to get the bytes backwards.
// Copy a payload into a frame, at most eight bytes, and set the length. Doing
// this in one place keeps the bound visible to the compiler: a loop that writes
// through an index the compiler cannot bound is a -Wstringop-overflow error on
// a newer GCC even when the caller is correct.
void set_payload(Frame& frame, const std::vector<std::uint8_t>& payload);

std::uint32_t get_u32(const std::uint8_t* p);
void put_u32(std::uint8_t* p, std::uint32_t v);

}  // namespace canopen
