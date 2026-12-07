// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/thread.hpp"
#include "perimortem/memory/container/set.hpp"

namespace Perimortem::Memory::Thread {

// Thread Set stores its control hashes and keys in the current thread's
// Bibliotheca archive. Every key lifetime ends before the allocation is
// remitted. The Set remains in its allocating thread through access, growth and
// destruction. Crossing a thread boundary requires copying its keys into
// Global storage.
template <typename key_type>
class Set final : public Container::Set<key_type, Allocator::Thread> {

 public:
  constexpr Set() = default;
  // Capacity construction allocates without creating keys. Explicit
  // construction prevents an integer from silently reserving storage.
  explicit Set(Count reserved_capacity) {
    Container::Set<key_type, Allocator::Thread>::ensure_capacity(
        reserved_capacity);
  }

  Set(const Set& rhs)
    requires(__is_constructible(key_type, const key_type&))
  {
    Container::Set<key_type, Allocator::Thread>::copy_from(rhs);
  }

  constexpr Set(Set&& rhs) {
    Container::Set<key_type, Allocator::Thread>::take(Core::Data::take(rhs));
  }

  constexpr ~Set() = default;

  auto operator=(const Set& rhs) -> Set&
    requires(__is_constructible(key_type, const key_type&))
  {
    if (this != &rhs) {
      Container::Set<key_type, Allocator::Thread>::clear();
      Container::Set<key_type, Allocator::Thread>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Set&& rhs) -> Set& {
    if (this != &rhs) {
      Container::Set<key_type, Allocator::Thread>::reset_storage();
      Container::Set<key_type, Allocator::Thread>::take(Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Thread
