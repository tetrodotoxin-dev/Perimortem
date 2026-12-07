// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "toolchain/compile/allocation.hpp"

#include "perimortem/memory/allocator/values.hpp"

namespace Perimortem::Memory::Allocator {

// Array supplies temporary typed storage during constant evaluation. Every
// capacity slot is alive, so value operations assign into existing objects.
class Array : public Values {
 public:
  template <typename type>
  using Allocation = Toolchain::Compile::Allocation<type>;

  template <typename type>
  static consteval auto allocate(Count count) -> Allocation<type> {
    return Allocation<type>(count);
  }

  template <typename type, typename factory_type>
  static consteval auto construct(type* destination, factory_type factory)
      -> type& {
    *destination = factory();
    return *destination;
  }

  template <typename type>
  static consteval auto relocate(type* destination, type& source) -> void {
    *destination = Core::Data::take(source);
  }

  // Resets removed values while keeping every array slot alive for later
  // assignment. The allocation eventually destroys the complete array.
  template <typename type>
  static constexpr auto destroy(type* data, Count count) -> void {
    for (Count index = 0; index < count; index++) {
      data[index] = type();
    }
  }

  template <typename type>
  static consteval auto replace(type* destination, type& source) -> void {
    *destination = Core::Data::take(source);
  }

  // The allocation owns the complete array and destroys it on replacement or
  // scope exit. Individual slots must stay alive until then.
  template <typename type>
  static constexpr auto deallocate(const Allocation<type>&, Count = 0) -> void {
  }

  static constexpr auto
      next_capacity(Count current, Count required, Count initial = 0) -> Count {
    return Values::next_capacity(current, required, initial);
  }
};

}  // namespace Perimortem::Memory::Allocator
