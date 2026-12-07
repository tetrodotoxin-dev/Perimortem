// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/thread.hpp"
#include "perimortem/memory/container/map.hpp"

namespace Perimortem::Memory::Thread {

// Thread Map stores its control hashes, keys and values in the current thread's
// Bibliotheca archive. Every key and value lifetime ends before the allocation
// is remitted. The Map remains in its allocating thread through access, growth
// and destruction. Crossing a thread boundary requires copying its key value
// pairs into Global storage.
template <typename key_type, typename value_type>
class Map final
    : public Container::Map<key_type, value_type, Allocator::Thread> {

 public:
  constexpr Map() = default;
  // Capacity construction allocates without creating key value pairs. Explicit
  // construction prevents an integer from silently reserving storage.
  explicit Map(Count reserved_capacity) {
    Container::Map<key_type, value_type, Allocator::Thread>::ensure_capacity(
        reserved_capacity);
  }

  Map(const Map& rhs)
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    Container::Map<key_type, value_type, Allocator::Thread>::copy_from(rhs);
  }

  constexpr Map(Map&& rhs) {
    Container::Map<key_type, value_type, Allocator::Thread>::take(
        Core::Data::take(rhs));
  }

  constexpr ~Map() = default;

  auto operator=(const Map& rhs) -> Map&
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    if (this != &rhs) {
      Container::Map<key_type, value_type, Allocator::Thread>::clear();
      Container::Map<key_type, value_type, Allocator::Thread>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Map&& rhs) -> Map& {
    if (this != &rhs) {
      Container::Map<key_type, value_type, Allocator::Thread>::reset_storage();
      Container::Map<key_type, value_type, Allocator::Thread>::take(
          Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Thread
