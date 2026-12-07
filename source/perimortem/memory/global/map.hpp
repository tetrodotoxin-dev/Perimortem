// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/container/map.hpp"

namespace Perimortem::Memory::Global {

// Global Map stores its control hashes, keys and values in process heap storage
// that can be released from any thread. This supports explicit transfer across
// thread boundaries at the cost of process allocator synchronization.
// Concurrent access still requires synchronization. Every key and value must
// independently permit access and destruction in the receiving thread.
template <typename key_type, typename value_type>
class Map final : public Container::Map<key_type, value_type, Allocator::Heap> {

 public:
  constexpr Map() = default;
  // Capacity construction allocates without creating key value pairs. Explicit
  // construction prevents an integer from silently reserving storage.
  explicit Map(Count reserved_capacity) {
    Container::Map<key_type, value_type, Allocator::Heap>::ensure_capacity(
        reserved_capacity);
  }

  Map(const Map& rhs)
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    Container::Map<key_type, value_type, Allocator::Heap>::copy_from(rhs);
  }

  constexpr Map(Map&& rhs) {
    Container::Map<key_type, value_type, Allocator::Heap>::take(
        Core::Data::take(rhs));
  }

  constexpr ~Map() = default;

  auto operator=(const Map& rhs) -> Map&
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    if (this != &rhs) {
      Container::Map<key_type, value_type, Allocator::Heap>::clear();
      Container::Map<key_type, value_type, Allocator::Heap>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Map&& rhs) -> Map& {
    if (this != &rhs) {
      Container::Map<key_type, value_type, Allocator::Heap>::reset_storage();
      Container::Map<key_type, value_type, Allocator::Heap>::take(
          Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Global
