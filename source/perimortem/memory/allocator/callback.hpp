// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#define TOOLCHAIN_PRIVATE_HEADER 1

#include "perimortem/core/diagnostics/log.hpp"
#include "perimortem/core/view/null_terminated.hpp"
#include "perimortem/memory/allocator/values.hpp"

namespace Perimortem::Memory::Allocator {
// Callback adapts a foreign allocator to the C++ container policy. The provider manages storage
// while Values handles construction and destruction in that storage.
template <typename element_type>
class Callback : public Values {
 public:
  template <typename type>
  class Block {
   public:
    constexpr Block() = default;
    constexpr Block(type* data, U64 bytes) : data(data), bytes(bytes) {}

    constexpr auto get_data() const -> type* { return data; }

    constexpr auto get_capacity() const -> Count { return bytes / sizeof(type); }

    constexpr auto get_byte_capacity() const -> U64 { return bytes; }

   private:
    type* data = nullptr;
    U64 bytes = 0;
  };

  template <typename type>
  using Allocation = Block<type>;

  Callback(
      void* context,
      U8* (*allocate)(void*, U64, U64, U64*),
      void (*release)(void*, U8*, U64, U64),
      U64 (*growth)(void*, U64, U64, U64))
      : context(context), allocate_callback(allocate), release_callback(release), growth(growth) {}

  template <typename type, Count alignment = alignof(type)>
  auto allocate(Count requested) const -> Block<type> {
    static_assert(__is_same(type, element_type));
    static_assert(alignment >= alignof(type) && (alignment & (alignment - 1)) == 0);
    if (requested > Count::max / sizeof(type)) [[unlikely]] {
      Core::Diagnostics::Log::fatal("Allocation size exceeds the Count range."_view);
    }

    const U64 required = U64(requested) * sizeof(type);
    U64 capacity = required;
    U8* data = allocate_callback(context, required, alignment, &capacity);
    const auto address = Core::Data::bit_cast<CppSize>(data);
    if (!data || capacity < required || capacity > CppSize(-1) || capacity > Count::max ||
        (address & (alignment - 1)) != 0) [[unlikely]] {
      Core::Diagnostics::Log::fatal(
          "Allocator did not supply the requested capacity and alignment."_view);
    }

    return Block<type>(Core::Data::cast<type>(data), capacity);
  }

  template <Count alignment = alignof(U8)>
  auto deallocate(Memory::Allocation<U8> block) const -> void {
    if (block.get_data()) {
      release_callback(context, block.get_data(), block.get_capacity(), alignment);
    }
  }

  template <typename type>
  auto deallocate(Block<type> block, Count size) const -> void {
    Values::destroy(block.get_data(), size);
    release_callback(
        context, Core::Data::cast<U8>(block.get_data()), block.get_byte_capacity(), alignof(type));
  }

  auto next_capacity(Count current, Count required, Count initial = 32) const -> Count {
    constexpr U64 maximum = Count::max / sizeof(element_type);
    if (required > maximum) [[unlikely]] {
      Core::Diagnostics::Log::fatal("Container capacity exceeds the Count range."_view);
    }

    if (!growth) {
      const Count capacity = Values::next_capacity(current, required, initial);
      return capacity > maximum ? Count(maximum) : capacity;
    }

    const U64 capacity = growth(
        context, U64(current) * sizeof(element_type), U64(required) * sizeof(element_type),
        U64(initial) * sizeof(element_type));
    const U64 elements = capacity / sizeof(element_type);
    if (elements < required || capacity > Count::max) [[unlikely]] {
      Core::Diagnostics::Log::fatal("Allocator returned an invalid growth capacity."_view);
    }

    return Count(elements);
  }

 private:
  void* context;
  U8* (*allocate_callback)(void*, U64, U64, U64*);
  void (*release_callback)(void*, U8*, U64, U64);
  U64 (*growth)(void*, U64, U64, U64);
};

}  // namespace Perimortem::Memory::Allocator
