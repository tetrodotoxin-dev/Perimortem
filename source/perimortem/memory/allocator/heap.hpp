// Tetrodotoxin Project
// Copyright (c) 2023-present Matt Kaes and contributors

#pragma once

#include "perimortem/memory/allocator/alignment.hpp"
#include "perimortem/memory/allocator/global.hpp"
#include "perimortem/memory/allocator/values.hpp"

namespace Perimortem::Memory::Allocator {
// Heap constructs values in process heap storage and releases them individually. Allocation and
// destruction may occur on different threads.
class Heap : public Values {
 public:
  template <typename type, Count alignment = alignof(type)>
  static auto allocate(Count count) -> Allocation<type> {
    auto storage = Global::allocate(
        Alignment<alignment, Global::allocation_alignment>::template get_allocation_size<type>(
            count));
    return Alignment<alignment, Global::allocation_alignment>::template apply<type>(storage);
  }

  // Destroys count current values and releases the complete allocation. The block must come from
  // this allocator and cannot be accessed after return. A custom alignment must match the
  // allocation request so release can recover the original address stored before the aligned
  // values.
  template <Count alignment = 0, typename type>
  static auto deallocate(Allocation<type> block, Count count = 0) -> void {
    constexpr Count required = alignment == 0 ? Count(alignof(type)) : alignment;
    Values::destroy(block.get_data(), count);
    Global::release(
        Alignment<required, Global::allocation_alignment>::get_original(
            Core::Data::cast<U8>(block.get_data())));
  }
};

}  // namespace Perimortem::Memory::Allocator
