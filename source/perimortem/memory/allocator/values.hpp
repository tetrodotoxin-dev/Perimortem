// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/memory/lifetime.hpp"

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocation.hpp"

namespace Perimortem::Memory::Allocator {

// Values supplies C++ object lifetime operations for allocators of raw storage.
// Construction and destruction leave allocation ownership with the allocator.
//
// Relocation keeps the source alive until its allocator destroys or reclaims
// it. Allocators with a shared lifetime can reuse copying while retaining the
// former values, and ordinary heap allocators can destroy them immediately.
class Values {
 public:
  template <typename type>
  using Allocation = Memory::Allocation<type>;

  // Constructs the factory's value directly in uninitialized storage.
  // Guaranteed copy elision supports immovable values at their final address.
  template <typename type, typename factory_type>
  static constexpr auto construct(type* destination, factory_type factory)
      -> type& {
    return Toolchain::Memory::Lifetime::construct<type>(
        destination, Core::Data::take(factory));
  }

  // Copies or moves `source` into uninitialized `destination` storage. Copying
  // preserves the source value when copy_first is selected. Either choice
  // leaves the source alive until its allocator destroys or reclaims it.
  template <Bool copy_first = False, typename type>
  static constexpr auto relocate(type* destination, type& source) -> void {
    if constexpr (
        (copy_first && __is_constructible(type, const type&)) ||
        !__is_constructible(type, type&&)) {
      const type& selected = source;
      const auto copy_value = [&selected] { return type(selected); };
      construct(destination, copy_value);
    } else {
      const auto move_value = [&source] {
        return type(Core::Data::take(source));
      };

      construct(destination, move_value);
    }
  }

  // Ends the supplied value lifetimes without releasing their storage.
  template <typename type>
  static constexpr auto destroy(type* data, Count count) -> void {
    if constexpr (!__is_trivially_destructible(type)) {
      for (Count index = 0; index < count; index++) {
        data[index].~type();
      }
    }
  }

  template <typename type>
  static constexpr auto replace(type* destination, type& source) -> void {
    destroy(destination, 1);
    relocate(destination, source);
  }

  // Evaluates the factory before replacing a value it may reference.
  template <typename type, typename factory_type>
  static constexpr auto replace(type* destination, factory_type factory)
      -> type& {
    type candidate = factory();
    destroy(destination, 1);

    const auto create_value = [&candidate] {
      if constexpr (__is_constructible(type, type&&)) {
        return type(Core::Data::take(candidate));
      } else {
        return type(candidate);
      }
    };

    return construct(destination, create_value);
  }

  // Doubles retained capacity while preserving requests too large to double.
  static constexpr auto next_capacity(
      Count current,
      Count required,
      Count initial = 32) -> Count {
    const Count doubled = current > Count(-1) / 2 ? Count(-1) : current * 2;
    const Count grown = doubled > initial ? doubled : initial;
    return grown > required ? grown : required;
  }
};

}  // namespace Perimortem::Memory::Allocator
