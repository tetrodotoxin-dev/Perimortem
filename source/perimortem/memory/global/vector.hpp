// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/allocator/heap.hpp"
#include "perimortem/memory/container/vector.hpp"

namespace Perimortem::Memory::Global {

// Global Vector uses the process heap so allocation and release can occur on
// different threads. This supports explicit transfer across thread boundaries
// at the cost of the process allocator's synchronization. The policy does not
// make concurrent access to one Vector safe, so sharing values across threads
// still requires proper locking. Each value must independently permit access
// and destruction in the receiving thread.
//
// Default construction reserves no storage. `get_access()` does not allocate.
// Insertion or an explicit capacity request establishes storage when needed.

template <typename type>
class Vector final : public Container::Vector<type, Allocator::Heap> {

 public:
  constexpr Vector() = default;
  // Capacity construction can allocate without changing size or creating
  // values. Explicit construction prevents an integer from silently reserving
  // storage.
  explicit Vector(Count reserved_capacity) {
    Container::Vector<type, Allocator::Heap>::ensure_capacity(
        reserved_capacity);
  }

  Vector(const Vector& rhs) {
    Container::Vector<type, Allocator::Heap>::copy_from(rhs);
  }

  // Copies the source values into a new process heap block. Explicit
  // construction exposes the possible allocation at the call site.
  explicit Vector(Core::View::Vector<type> source)
    requires(__is_constructible(type, const type&))
  {
    Container::Vector<type, Allocator::Heap>::copy_from(source);
  }

  constexpr Vector(Vector&& rhs) {
    Container::Vector<type, Allocator::Heap>::take(Core::Data::take(rhs));
  }

  constexpr ~Vector() = default;

  auto operator=(const Vector& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Heap>::clear();
      Container::Vector<type, Allocator::Heap>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Vector&& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Heap>::reset();
      Container::Vector<type, Allocator::Heap>::take(Core::Data::take(rhs));
    }

    return *this;
  }

  auto operator=(Core::View::Vector<type> source) -> Vector&
    requires(__is_constructible(type, const type&))
  {
    // Materialize every source value before releasing this block because
    // `source` may reference this Vector.
    Vector replacement(source);
    *this = Core::Data::take(replacement);
    return *this;
  }
};

}  // namespace Perimortem::Memory::Global
