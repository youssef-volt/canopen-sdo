// canopen-sdo: read and write objects on one CANopen node.
//
// --simulate runs a slave in this process on an in-process bus and talks to it,
// so the whole path (frame arithmetic, SDO, aborts, NMT) runs without a CAN
// interface. That is the mode CI runs, and the numbers it prints are the
// numbers in the README.
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include "canopen/bus.hpp"
#include "canopen/client.hpp"
#include "canopen/slave.hpp"

namespace {

[[noreturn]] void usage(const std::string& why) {
  std::cerr << "canopen-sdo: " << why << "\n"
            << "usage: canopen-sdo --simulate [--node N]\n"
            << "       canopen-sdo --node N --read 0xINDEX[:SUB]\n"
            << "       canopen-sdo --node N --write 0xINDEX[:SUB]=VALUE [--size 1|2|4]\n";
  std::exit(2);
}

std::uint32_t parse_hex(const std::string& text) { return static_cast<std::uint32_t>(std::stoul(text, nullptr, 0)); }

void split_index(const std::string& text, std::uint16_t& index, std::uint8_t& subindex) {
  const std::size_t colon = text.find(':');
  index = static_cast<std::uint16_t>(parse_hex(text.substr(0, colon)));
  subindex = colon == std::string::npos ? 0 : static_cast<std::uint8_t>(parse_hex(text.substr(colon + 1)));
}

int run_simulate(std::uint8_t node) {
  canopen::Bus bus;
  canopen::Slave slave(bus, node);
  slave.add(0x1000, 0, 0x00020192, 4, false);  // device type
  slave.add(0x1001, 0, 0x00, 1, false);        // error register
  slave.add(0x1017, 0, 1000, 2, true);         // heartbeat producer time, ms
  slave.add(0x6040, 0, 0x0000, 2, true);       // controlword
  slave.add(0x6041, 0, 0x0250, 2, false);      // statusword

  canopen::Client client(bus, node);

  const std::uint32_t device_type = client.upload(0x1000, 0);
  const std::uint32_t statusword = client.upload(0x6041, 0);
  client.download(0x6040, 0, 0x0006, 2);
  client.download(0x1017, 0, 250, 2);
  const std::uint32_t controlword = client.upload(0x6040, 0);
  const std::uint32_t heartbeat_ms = client.upload(0x1017, 0);

  client.nmt(canopen::NmtCommand::Start);
  slave.heartbeat();
  const canopen::NmtState state = client.heartbeat_state();

  std::size_t aborts = 0;
  std::string abort_text;
  try {
    client.upload(0x2222, 0);  // nothing lives there
  } catch (const canopen::SdoError& e) {
    ++aborts;
    abort_text = e.what();
  }
  try {
    client.download(0x6041, 0, 1, 2);  // the statusword is read-only
  } catch (const canopen::SdoError& e) {
    ++aborts;
    abort_text = e.what();
  }

  std::cout << "device type   0x" << std::hex << device_type << std::dec << "\n";
  std::cout << "statusword    0x" << std::hex << statusword << std::dec << "\n";
  std::cout << "controlword   0x" << std::hex << controlword << std::dec << " (after writing 0x6)\n";
  std::cout << "heartbeat ms  " << heartbeat_ms << "\n";
  std::cout << "nmt state     " << canopen::nmt_state_name(state) << "\n";
  std::cout << "last abort    " << abort_text << "\n";

  const bool ok = device_type == 0x00020192 && controlword == 0x0006 && heartbeat_ms == 250 &&
                  state == canopen::NmtState::Operational && aborts == 2;
  std::cout << "RESULT node=" << static_cast<int>(node) << " uploads=" << slave.uploads()
            << " downloads=" << slave.downloads() << " aborts=" << slave.aborts()
            << " nmt=" << slave.nmt_commands() << " state=" << canopen::nmt_state_name(state)
            << " frames=" << bus.sent() << " undelivered=" << bus.undelivered()
            << " ok=" << (ok ? 1 : 0) << "\n";
  return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  bool simulate = false;
  std::uint8_t node = 5;
  std::string read_index;
  std::string write_spec;
  std::uint8_t size = 4;

  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    const auto next = [&]() -> std::string {
      if (i + 1 >= argc) usage("missing value after " + a);
      return argv[++i];
    };
    if (a == "--simulate") simulate = true;
    else if (a == "--node") node = static_cast<std::uint8_t>(std::stoi(next()));
    else if (a == "--read") read_index = next();
    else if (a == "--write") write_spec = next();
    else if (a == "--size") size = static_cast<std::uint8_t>(std::stoi(next()));
    else if (a == "--help" || a == "-h") usage("help requested");
    else usage("unknown argument " + a);
  }

  if (simulate) return run_simulate(node);
  if (read_index.empty() && write_spec.empty()) usage("nothing to do: pass --simulate, --read or --write");

  // The parse of --read/--write is kept here on purpose: it is the surface a
  // real build would use, and the error message shows that the request was
  // understood before it was refused.
  std::uint16_t index = 0;
  std::uint8_t subindex = 0;
  if (!read_index.empty()) {
    split_index(read_index, index, subindex);
    std::cerr << "canopen-sdo: no CAN interface in this build; would read 0x" << std::hex << index
              << std::dec << ":" << static_cast<int>(subindex) << " from node "
              << static_cast<int>(node) << "\n";
  } else {
    split_index(write_spec.substr(0, write_spec.find('=')), index, subindex);
    std::cerr << "canopen-sdo: no CAN interface in this build; would write 0x" << std::hex << index
              << std::dec << ":" << static_cast<int>(subindex) << " as " << static_cast<int>(size)
              << " byte(s) on node " << static_cast<int>(node) << "\n";
  }
  std::cerr << "canopen-sdo: only --simulate is wired up. See the Limits section of the README.\n";
  return 2;
}
