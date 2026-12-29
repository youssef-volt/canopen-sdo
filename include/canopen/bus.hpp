// An in-process CAN bus.
//
// A real CANopen tool talks to a socket on a CAN interface. This one talks to a
// bus object that delivers frames to registered nodes when it is pumped, which
// means the whole protocol path - client, frame arithmetic, slave, abort codes -
// runs in a test with no interface, no kernel module and no timing assumption.
#pragma once

#include <cstddef>
#include <deque>
#include <functional>
#include <map>
#include <vector>

#include "canopen/frame.hpp"

namespace canopen {

class Bus {
 public:
  using Handler = std::function<void(const Frame&)>;

  // Register the handler for one node id. A frame whose identifier carries a
  // node id nobody registered is counted as undelivered and dropped, which is
  // what a real bus does with a device that is not there.
  void add_node(std::uint8_t node, Handler handler);

  void send(const Frame& frame);

  // Deliver queued frames, including frames sent by handlers in response, until
  // the queue is empty. Returns the number of frames delivered. Bounded so a
  // pair of nodes that answer each other forever cannot hang a test.
  std::size_t pump(std::size_t max_rounds = 64);

  std::size_t sent() const { return sent_; }
  std::size_t undelivered() const { return undelivered_; }

 private:
  // Several listeners can sit on one node id: a slave watches its SDO receive
  // identifier while a client watches the same node's transmit identifier, and
  // both carry the node id in the low seven bits.
  std::map<std::uint8_t, std::vector<Handler>> nodes_;
  std::deque<Frame> queue_;
  std::size_t sent_ = 0;
  std::size_t undelivered_ = 0;
};

}  // namespace canopen
