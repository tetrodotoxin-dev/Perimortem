// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/allocator/thread.hpp"
#include "perimortem/memory/container/bytes.hpp"

namespace Perimortem::Memory::Thread {

// Thread Bytes uses the current thread's Bibliotheca archive. This avoids
// process wide allocation synchronization and reuses the archive's size class
// blocks. A Bytes object holding storage remains in its allocating thread
// through access, growth and destruction. Crossing a thread boundary requires
// copying its values into Global storage.
//
// Default construction reserves no storage. `get_access()` does not allocate.
// Insertion or an explicit capacity request establishes storage when needed.

class Bytes final : public Container::Bytes<Allocator::Thread> {

 public:
  constexpr Bytes() = default;
  // Capacity construction can allocate without changing size.
  // Explicit construction prevents an integer from silently reserving storage.
  explicit Bytes(Count reserved_capacity) {
    Container::Bytes<Allocator::Thread>::ensure_capacity(reserved_capacity);
  }

  // Copies the source values into a new Bibliotheca block. Explicit
  // construction exposes the possible allocation at the call site.
  explicit Bytes(Core::View::Bytes view) {
    Container::Bytes<Allocator::Thread>::copy(view);
  }

  Bytes(const Bytes& rhs) {
    Container::Bytes<Allocator::Thread>::copy(rhs.get_view());
  }

  constexpr Bytes(Bytes&& rhs) {
    Container::Bytes<Allocator::Thread>::take(Core::Data::take(rhs));
  }

  constexpr ~Bytes() = default;

  auto operator=(Core::View::Bytes view) -> Bytes& {
    Container::Bytes<Allocator::Thread>::copy(view);
    return *this;
  }

  auto operator=(const Bytes& rhs) -> Bytes& {
    if (this != &rhs) {
      Container::Bytes<Allocator::Thread>::copy(rhs.get_view());
    }

    return *this;
  }

  auto operator=(Bytes&& rhs) -> Bytes& {
    if (this != &rhs) {
      Container::Bytes<Allocator::Thread>::reset();
      Container::Bytes<Allocator::Thread>::take(Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Thread
