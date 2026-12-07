// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/memory/allocator/alignment.hpp"
#include "perimortem/memory/allocator/arena.hpp"
#include "perimortem/memory/allocator/values.hpp"

namespace Perimortem::Memory::Allocator {

// Managed constructs values under one Arena lifetime. Earlier allocations and
// their values remain accessible until the Arena resets or is destroyed.
//
// Removal and replacement never invoke individual destructors. Values cannot
// depend on individual destructors to release separate allocations or handles.
// Arena reset invalidates every pointer and reference together. Nested
// Managed values are copied into this Arena when their source uses another.
class Managed : public Values {
 public:
  // An Arena selects a shared lifetime rather than supplying stored values.
  // Explicit construction prevents an Arena from silently becoming an
  // allocator.
  constexpr explicit Managed(Arena& arena) : arena(arena) {}

  template <typename type>
  static constexpr auto needs_materialization() -> bool {
    return (__is_constructible(type, Arena&, const type&) &&
            requires(const type& value) { value.get_arena(); }) ||
           __is_constructible(type, Managed&, type&&);
  }

  template <typename type, Count alignment = alignof(type)>
  auto allocate(Count count) -> Allocation<type> {
    auto storage = arena.allocate(
        Alignment<alignment, Arena::arena_alignment>::
            template get_allocation_size<type>(count));
    return Alignment<alignment, Arena::arena_alignment>::template apply<type>(
        Memory::Allocation<U8>(storage.get_data(), storage.get_size()));
  }

  // Constructs values under this Arena, copying nested Managed storage when
  // necessary so resetting the source Arena cannot invalidate the new value.
  template <typename type, typename factory_type>
  auto construct(type* destination, factory_type factory) -> type& {
    if constexpr (needs_materialization<type>()) {
      // A composite value can contain members with destructors. Staging the
      // complete value in the Arena avoids introducing individual destruction
      // while its members are rebound to this Arena.
      auto storage = allocate<type>(1);
      type& candidate =
          Values::construct(storage.get_data(), Core::Data::take(factory));
      const auto create_value = [this, &candidate] {
        return materialize(candidate);
      };

      return Values::construct(destination, create_value);
    } else {
      return Values::construct(destination, Core::Data::take(factory));
    }
  }

  // Copies `source` into `destination` storage when possible so earlier Arena
  // blocks keep their values after growth. A move only source stays alive in
  // its moved from state until the Arena resets.
  template <typename type>
  static auto relocate(type* destination, type& source) -> void {
    Values::relocate<True>(destination, source);
  }

  template <typename type>
  static constexpr auto destroy(type*, Count) -> void {}

  template <Count = 0, typename type>
  static constexpr auto deallocate(Allocation<type>, Count = 0) -> void {}

  template <typename type>
  static auto replace(type* destination, type& source) -> void {
    relocate(destination, source);
  }

  // Stages the source in Arena storage before overwriting an aliased value.
  // The staging value shares the Arena lifetime and needs no destructor.
  template <typename type, typename factory_type>
  auto replace(type* destination, factory_type factory) -> type& {
    auto storage = allocate<type>(1);
    type& candidate =
        Values::construct(storage.get_data(), Core::Data::take(factory));
    const auto create_value = [this, &candidate] {
      return materialize(candidate);
    };

    return Values::construct(destination, create_value);
  }

  // Reuses this Arena's values and copies values belonging to another Arena.
  // Composite values can accept this allocator to apply the same rule to
  // their members without exposing their layout to the allocator.
  template <typename type>
  auto materialize(type& source) -> type {
    if constexpr (__is_constructible(type, Arena&, const type&) && requires {
                    source.get_arena();
                  }) {

      if (&source.get_arena() != &arena) {
        return type(arena, source);
      }
    } else if constexpr (__is_constructible(type, Managed&, type&&)) {
      return type(*this, Core::Data::take(source));
    }

    if constexpr (__is_constructible(type, type&&)) {
      return type(Core::Data::take(source));
    } else {
      return type(source);
    }
  }

  constexpr auto get_arena() const -> Arena& { return arena; }

  static constexpr auto
      next_capacity(Count current, Count required, Count initial = 8) -> Count {
    return Values::next_capacity(current, required, initial);
  }

 private:
  Arena& arena;
};

}  // namespace Perimortem::Memory::Allocator
