// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/vector.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/managed.hpp"
#include "perimortem/memory/container/vector.hpp"

namespace Perimortem::Memory::Managed {

// Managed Vector allocates every attached block from its recorded Arena, which
// must therefore be supplied during construction. Arena bump allocation makes
// growth fast by trading independent release for a shared lifetime. Every
// pointer and reference remains accessible only while that Arena is alive.
// Growth constructs a new current allocation without reclaiming the former
// block. A reference into the former block continues to designate the value
// left there by relocation and does not follow later Vector writes.
//
// `Arena::reset()` reclaims every block together. Clearing, replacement and
// destruction therefore invoke no value destructors. Value types cannot depend
// on individual destructors to release separate allocations, handles or
// Bibliotheca blocks. Every address retained by a value remains valid only
// under the same Arena. `Arena::reset()` invalidates every value pointer and
// reference and ends access to all values together.
//
// Copy construction uses the source Arena. Assignment retains the destination
// Arena and materializes an independent copy of the source values there. Move
// construction transfers the source Arena and current allocation without
// relocating values or invoking destructors, leaving the source empty.
// Writable access does not reserve storage. Vector::reset() detaches the
// current block, but only Arena::reset() reclaims it.
template <typename type>
class Vector final : public Container::Vector<type, Allocator::Managed> {

 public:
  Vector() = delete;
  // An Arena selects the allocation and value lifetime policy rather than
  // supplying values. Explicit construction prevents an Arena argument from
  // implicitly creating an empty Vector.
  constexpr explicit Vector(Allocator::Arena& selected_arena)
      : Container::Vector<type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {}

  Vector(Allocator::Arena& selected_arena, Count reserved_capacity)
      : Container::Vector<type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Vector<type, Allocator::Managed>::ensure_capacity(
        reserved_capacity);
  }

  Vector(Allocator::Arena& selected_arena, Core::View::Vector<type> source)
      : Container::Vector<type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Vector<type, Allocator::Managed>::copy_from(source);
  }

  Vector(Allocator::Arena& selected_arena, const Vector& source)
      : Container::Vector<type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Vector<type, Allocator::Managed>::copy_from(source);
  }

  Vector(const Vector& rhs)
      : Container::Vector<type, Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Vector<type, Allocator::Managed>::copy_from(rhs);
  }

  constexpr Vector(Vector&& rhs)
      : Container::Vector<type, Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Vector<type, Allocator::Managed>::take(Core::Data::take(rhs));
  }

  constexpr ~Vector() = default;

  auto operator=(const Vector& rhs) -> Vector& {
    if (this != &rhs) {
      Container::Vector<type, Allocator::Managed>::clear();
      Container::Vector<type, Allocator::Managed>::copy_from(rhs);
    }

    return *this;
  }

  auto operator=(Core::View::Vector<type> source) -> Vector&
    requires(__is_constructible(type, const type&))
  {
    // Materialize every source value before detaching this block because
    // `source` may reference this Vector. Assignment preserves the selected
    // Arena.
    Vector replacement(get_arena(), source);
    Container::Vector<type, Allocator::Managed>::reset();
    Container::Vector<type, Allocator::Managed>::take(
        Core::Data::take(replacement));
    return *this;
  }

  constexpr auto get_arena() const -> Allocator::Arena& {
    return Container::Vector<type, Allocator::Managed>::get_allocator()
        .get_arena();
  }
};

}  // namespace Perimortem::Memory::Managed
