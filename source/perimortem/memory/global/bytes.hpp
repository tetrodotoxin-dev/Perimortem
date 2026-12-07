// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/container/bytes.hpp"

namespace Perimortem::Memory::Global {

// Global Bytes uses the process heap so allocation and release can occur on
// different threads. This supports explicit transfer across thread boundaries
// at the cost of the process allocator's synchronization. The policy does not
// make concurrent access to one Bytes object safe, so sharing data across
// threads still requires proper locking.
//
// Default construction reserves no storage. `get_access()` does not allocate.
// Insertion or an explicit capacity request establishes storage when needed.

class Bytes final : public Container::Bytes<Allocator::Heap> {

 public:
  constexpr Bytes() = default;
  // Capacity construction can allocate without changing size.
  // Explicit construction prevents an integer from silently reserving storage.
  explicit Bytes(Count reserved_capacity) {
    Container::Bytes<Allocator::Heap>::ensure_capacity(reserved_capacity);
  }

  // Copies the source values into a new process heap block. Explicit
  // construction exposes the possible allocation at the call site.
  explicit Bytes(Core::View::Bytes view) {
    Container::Bytes<Allocator::Heap>::copy(view);
  }

  Bytes(const Bytes& rhs) {
    Container::Bytes<Allocator::Heap>::copy(rhs.get_view());
  }

  constexpr Bytes(Bytes&& rhs) {
    Container::Bytes<Allocator::Heap>::take(Core::Data::take(rhs));
  }

  constexpr ~Bytes() = default;

  auto operator=(Core::View::Bytes view) -> Bytes& {
    Container::Bytes<Allocator::Heap>::copy(view);
    return *this;
  }

  auto operator=(const Bytes& rhs) -> Bytes& {
    if (this != &rhs) {
      Container::Bytes<Allocator::Heap>::copy(rhs.get_view());
    }

    return *this;
  }

  auto operator=(Bytes&& rhs) -> Bytes& {
    if (this != &rhs) {
      Container::Bytes<Allocator::Heap>::reset();
      Container::Bytes<Allocator::Heap>::take(Core::Data::take(rhs));
    }

    return *this;
  }
};

}  // namespace Perimortem::Memory::Global
