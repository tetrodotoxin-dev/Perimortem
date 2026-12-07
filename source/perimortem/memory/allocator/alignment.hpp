// # Tetrodotoxin
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/core/data.hpp"
#include "perimortem/memory/allocation.hpp"

namespace Perimortem::Memory::Allocator {

// Aligns a value block while preserving the address required by its allocator.
// Requests within the allocator's guarantee pass through. Stronger alignments
// reserve padding and one original address immediately before the values, so
// growth and release can still return the exact original block.
template <Count required_alignment, Count source_alignment>
class Alignment {
  static_assert(required_alignment != 0);
  static_assert((required_alignment & (required_alignment - 1)) == 0);

 public:
  // Preserve an overflowing request as an impossible allocation size rather
  // than wrapping it into a small block with an unsafe advertised capacity.
  template <typename type>
  static constexpr auto get_allocation_size(Count count) -> Count {
    static_assert(required_alignment >= alignof(type));
    if (count == 0) {
      return 0;
    }

    const Count bytes =
        count > Count(-1) / sizeof(type) ? Count(-1) : count * sizeof(type);
    if constexpr (required_alignment <= source_alignment) {
      return bytes;
    } else {
      constexpr Count overhead = required_alignment - 1 + sizeof(U8*);
      return bytes > Count(-1) - overhead ? Count(-1) : bytes + overhead;
    }
  }

  template <typename type>
  static auto apply(Allocation<U8> storage) -> Allocation<type> {
    if constexpr (required_alignment <= source_alignment) {
      return Allocation<type>(
          Core::Data::cast<type>(storage.get_data()),
          storage.get_capacity() / sizeof(type));
    } else {
      U8* original = storage.get_data();
      if (!original) {
        return Allocation<type>(
            Core::Data::cast<type>(storage.get_data()),
            storage.get_capacity() / sizeof(type));
      }

      const CppSize address = Core::Data::bit_cast<CppSize>(original);
      const Count offset =
          Core::Data::align<required_alignment>(address + sizeof(U8*)) -
          address;
      U8* aligned = original + offset;
      Core::Data::copy(aligned - sizeof(U8*), &original);
      return Allocation<type>(
          Core::Data::cast<type>(aligned),
          (storage.get_capacity() - offset) / sizeof(type));
    }
  }

  static auto get_original(U8* data) -> U8* {
    if constexpr (required_alignment <= source_alignment) {
      return data;
    } else {
      if (!data) {
        return nullptr;
      }

      U8* original = nullptr;
      Core::Data::copy(
          Core::Data::cast<U8>(&original), data - sizeof(U8*), sizeof(U8*));
      return original;
    }
  }
};

}  // namespace Perimortem::Memory::Allocator
