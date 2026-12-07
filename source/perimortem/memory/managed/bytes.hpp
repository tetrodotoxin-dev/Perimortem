// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/core/view/bytes.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/managed.hpp"
#include "perimortem/memory/container/bytes.hpp"

namespace Perimortem::Memory::Managed {

// Managed Bytes allocates every attached block from its recorded Arena, which
// must therefore be supplied during construction. Arena bump allocation makes
// growth fast by trading independent release for a shared lifetime. Every View
// remains accessible only while that Arena is alive. After mutation, an earlier
// View has no guaranteed relationship to the current values because the
// operation may reuse or replace the block. `reset()` detaches the Bytes object
// while earlier Views continue to designate their former block until Arena
// reset.
//
// Copy construction uses the source Arena. Assignment retains the destination
// Arena and materializes an independent copy of the source values there. Move
// construction transfers the source Arena and current allocation, leaving the
// source empty. Writable access does not reserve storage. Bytes::reset()
// detaches the current block, but only Arena::reset() reclaims it.
class Bytes final : public Container::Bytes<Allocator::Managed> {

 public:
  Bytes() = delete;
  // An Arena selects the allocation and lifetime policy rather than supplying
  // byte values. Explicit construction prevents an Arena argument from
  // implicitly creating an empty Bytes object.
  constexpr explicit Bytes(Allocator::Arena& selected_arena)
      : Container::Bytes<Allocator::Managed>(
            Allocator::Managed(selected_arena)) {}
  Bytes(Allocator::Arena& selected_arena, Count reserved_capacity)
      : Container::Bytes<Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Bytes<Allocator::Managed>::ensure_capacity(reserved_capacity);
  }

  Bytes(Allocator::Arena& selected_arena, Core::View::Bytes view)
      : Container::Bytes<Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Bytes<Allocator::Managed>::copy(view);
  }

  Bytes(Allocator::Arena& selected_arena, const Bytes& rhs)
      : Container::Bytes<Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Bytes<Allocator::Managed>::copy(rhs.get_view());
  }

  Bytes(const Bytes& rhs)
      : Container::Bytes<Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Bytes<Allocator::Managed>::copy(rhs.get_view());
  }

  constexpr Bytes(Bytes&& rhs)
      : Container::Bytes<Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Bytes<Allocator::Managed>::take(Core::Data::take(rhs));
  }

  constexpr ~Bytes() = default;

  auto operator=(Core::View::Bytes view) -> Bytes& {
    Container::Bytes<Allocator::Managed>::copy(view);
    return *this;
  }

  auto operator=(const Bytes& rhs) -> Bytes& {
    if (this != &rhs) {
      Container::Bytes<Allocator::Managed>::copy(rhs.get_view());
    }

    return *this;
  }

  constexpr auto get_arena() const -> Allocator::Arena& {
    return Container::Bytes<Allocator::Managed>::get_allocator().get_arena();
  }
};

}  // namespace Perimortem::Memory::Managed
