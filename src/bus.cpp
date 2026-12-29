#include "canopen/bus.hpp"

namespace canopen {

void Bus::add_node(std::uint8_t node, Handler handler) { nodes_[node].push_back(std::move(handler)); }

void Bus::send(const Frame& frame) {
  ++sent_;
  queue_.push_back(frame);
}

std::size_t Bus::pump(std::size_t max_rounds) {
  std::size_t delivered = 0;
  std::size_t rounds = 0;
  while (!queue_.empty() && rounds < max_rounds) {
    ++rounds;
    // One round delivers the frames queued before it started, so a handler's
    // answer lands in the next round rather than in the middle of this one.
    const std::size_t this_round = queue_.size();
    for (std::size_t i = 0; i < this_round; ++i) {
      const Frame frame = queue_.front();
      queue_.pop_front();
      const std::uint8_t node = node_of(frame);
      const auto it = nodes_.find(node);
      if (it == nodes_.end()) {
        ++undelivered_;
        continue;
      }
      ++delivered;
      for (const Handler& handler : it->second) handler(frame);
    }
  }
  return delivered;
}

}  // namespace canopen
