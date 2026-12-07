// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/allocator/thread.hpp"
#include "perimortem/memory/container/vector.hpp"

namespace Perimortem::Memory::Thread {

// Thread Vector uses the current thread's Bibliotheca archive. This avoids
// process wide allocation synchronization and reuses the archive's size class
// blocks. Every value lifetime ends before its block is remitted. A Vector
// holding storage remains in its allocating thread through access, growth and
// destruction. Crossing a thread boundary requires copying its values into
// Global storage.
//
// Default construction reserves no storage. `get_access()` does not allocate.
// Insertion or an explicit capacity request establishes storage when needed.

template <typename type>
class Vector final : public Container::Vector<type, Allocator::Thread> {

 public:
  constexpr Vector() = default;
  // Capacity construction can allocate without changing size or creating
  // values. Explicit construction prevents an integer from silently reserving
  // storage.
  explicit Vector(Count reserved_capacity) {
    Container::Vector<type, Allocator::Thread>::ensure_capacity(
        reserved_capacity);
  }

  Vector(const Vector& rhs) {
    Container::Vector<type, Allocator::Thread>::copy_from(rhs);
  }

  // Copies the source values into a new Bibliotheca block. Explicit
  // construction exposes the possible allocation at the call site.
  explicit Vector(Core::View::Vector<type> source)
    requires(__is_constructible(type, const type&))
  {
    Container::Vector<type, Allocator::Thread>::copy_from(source);
  }

  constexpr Vector(Vector&& rhs) {
    Container::Vector<type, Allocator::Thread>::take(Core::Data::take(rhs));
  }

  constexpr ~Vector() = default;

  auto operator=(const Vector& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Thread>::clear();
      Container::Vector<type, Allocator::Thread>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Vector&& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Thread>::reset();
      Container::Vector<type, Allocator::Thread>::take(Core::Data::take(rhs));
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

}  // namespace Perimortem::Memory::Thread
