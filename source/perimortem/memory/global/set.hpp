// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/container/set.hpp"

namespace Perimortem::Memory::Global {

// Global Set stores its control hashes and keys in process heap storage that
// can be released from any thread. This supports explicit transfer across
// thread boundaries at the cost of process allocator synchronization.
// Concurrent access still requires synchronization. Every key must
// independently permit access and destruction in the receiving thread.
template <typename key_type>
class Set final : public Container::Set<key_type, Allocator::Heap> {

 public:
  constexpr Set() = default;
  // Capacity construction allocates without creating keys. Explicit
  // construction prevents an integer from silently reserving storage.
  explicit Set(Count reserved_capacity) {
    Container::Set<key_type, Allocator::Heap>::ensure_capacity(
        reserved_capacity);
  }

  Set(const Set& rhs)
    requires(__is_constructible(key_type, const key_type&))
  {
    Container::Set<key_type, Allocator::Heap>::copy_from(rhs);
  }

  constexpr Set(Set&& rhs) {
    Container::Set<key_type, Allocator::Heap>::take(Core::Data::take(rhs));
  }

  constexpr ~Set() = default;

  auto operator=(const Set& rhs) -> Set&
    requires(__is_constructible(key_type, const key_type&))
  {
    if (this != &rhs) {
      Container::Set<key_type, Allocator::Heap>::clear();
      Container::Set<key_type, Allocator::Heap>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Set&& rhs) -> Set& {
    if (this != &rhs) {
      Container::Set<key_type, Allocator::Heap>::reset_storage();
      Container::Set<key_type, Allocator::Heap>::take(Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Global
