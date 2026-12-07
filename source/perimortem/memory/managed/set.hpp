// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/managed.hpp"
#include "perimortem/memory/container/set.hpp"

namespace Perimortem::Memory::Managed {

// Managed Set stores control hashes and keys under one Arena lifetime.
// Rehashing constructs a current table while former keys remain at their
// previous addresses until the Arena resets. A pointer to a former key
// continues to designate the key left by that copy or move and does not follow
// later Set changes.
//
// Arena reset reclaims the table allocations together. Clearing, removal and
// destruction therefore invoke no key destructors. Key types cannot depend on
// individual destructors to release separate allocations, handles or
// Bibliotheca blocks. Every address retained by a key remains valid only under
// the same Arena.
//
// The current table is allocated from the recorded Arena. Copy construction
// creates an independent table in the source Arena. Assignment retains the
// destination Arena and copies the current keys into its storage. Move
// construction adopts the source Arena and table, leaving the source empty.
template <typename key_type>
class Set final : public Container::Set<key_type, Allocator::Managed> {

 public:
  Set() = delete;
  // An Arena selects the allocation and key lifetime policy rather than
  // supplying keys. Explicit construction prevents an Arena argument from
  // implicitly creating an empty Set.
  constexpr explicit Set(Allocator::Arena& selected_arena)
      : Container::Set<key_type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {}

  Set(Allocator::Arena& selected_arena, Count reserved_capacity)
      : Container::Set<key_type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Set<key_type, Allocator::Managed>::ensure_capacity(
        reserved_capacity);
  }

  Set(Allocator::Arena& selected_arena, const Set& source)
    requires(__is_constructible(key_type, const key_type&))
      : Container::Set<key_type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Set<key_type, Allocator::Managed>::copy_from(source);
  }

  Set(const Set& rhs)
    requires(__is_constructible(key_type, const key_type&))
      : Container::Set<key_type, Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Set<key_type, Allocator::Managed>::copy_from(rhs);
  }

  constexpr Set(Set&& rhs)
      : Container::Set<key_type, Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Set<key_type, Allocator::Managed>::take(Core::Data::take(rhs));
  }

  constexpr ~Set() = default;

  auto operator=(const Set& rhs) -> Set&
    requires(__is_constructible(key_type, const key_type&))
  {
    if (this != &rhs) {
      Container::Set<key_type, Allocator::Managed>::clear();
      Container::Set<key_type, Allocator::Managed>::copy_from(rhs);
    }

    return *this;
  }

  constexpr auto get_arena() const -> Allocator::Arena& {
    return Container::Set<key_type, Allocator::Managed>::get_allocator()
        .get_arena();
  }
};

}  // namespace Perimortem::Memory::Managed
