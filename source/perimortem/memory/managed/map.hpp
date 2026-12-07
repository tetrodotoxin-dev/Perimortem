// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/managed.hpp"
#include "perimortem/memory/container/map.hpp"

namespace Perimortem::Memory::Managed {

// Managed Map stores control hashes, keys and values under one Arena lifetime.
// Rehashing constructs a current table while former keys and values remain at
// their previous addresses until the Arena resets. A pointer to a former key or
// value continues to designate the key or value left by that copy or move and
// does not follow later Map writes.
//
// Arena reset reclaims the table allocations together. Clearing, removal,
// replacement and destruction therefore invoke no key or value destructors.
// Key and value types cannot depend on individual destructors to release
// separate allocations, handles or Bibliotheca blocks. Every address they
// retain remains valid only under the same Arena.
//
// The current table is allocated from the recorded Arena. Copy construction
// creates an independent table in the source Arena. Assignment retains the
// destination Arena and copies the current key value pairs into its storage.
// Move construction adopts the source Arena and table, leaving the source
// empty.
template <typename key_type, typename value_type>
class Map final
    : public Container::Map<key_type, value_type, Allocator::Managed> {

 public:
  Map() = delete;
  // An Arena selects the allocation and key and value lifetime policy rather
  // than supplying key value pairs. Explicit construction prevents an Arena
  // argument from implicitly creating an empty Map.
  constexpr explicit Map(Allocator::Arena& selected_arena)
      : Container::Map<key_type, value_type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {}

  Map(Allocator::Arena& selected_arena, Count reserved_capacity)
      : Container::Map<key_type, value_type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Map<key_type, value_type, Allocator::Managed>::ensure_capacity(
        reserved_capacity);
  }

  Map(Allocator::Arena& selected_arena, const Map& source)
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
      : Container::Map<key_type, value_type, Allocator::Managed>(
            Allocator::Managed(selected_arena)) {
    Container::Map<key_type, value_type, Allocator::Managed>::copy_from(source);
  }

  Map(const Map& rhs)
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
      : Container::Map<key_type, value_type, Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Map<key_type, value_type, Allocator::Managed>::copy_from(rhs);
  }

  constexpr Map(Map&& rhs)
      : Container::Map<key_type, value_type, Allocator::Managed>(
            Allocator::Managed(rhs.get_arena())) {
    Container::Map<key_type, value_type, Allocator::Managed>::take(
        Core::Data::take(rhs));
  }

  constexpr ~Map() = default;

  auto operator=(const Map& rhs) -> Map&
    requires(
        __is_constructible(key_type, const key_type&) &&
        __is_constructible(value_type, const value_type&))
  {
    if (this != &rhs) {
      Container::Map<key_type, value_type, Allocator::Managed>::clear();
      Container::Map<key_type, value_type, Allocator::Managed>::copy_from(rhs);
    }

    return *this;
  }

  constexpr auto get_arena() const -> Allocator::Arena& {
    return Container::Map<
               key_type, value_type, Allocator::Managed>::get_allocator()
        .get_arena();
  }
};

}  // namespace Perimortem::Memory::Managed
